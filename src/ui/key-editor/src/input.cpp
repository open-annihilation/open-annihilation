// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key editor's pointer, keys, typed search, wheel and controller.
// The host passes what the platform produced. This file changes the model
// and the screen state, and tells the host when to ask or to close.
#include "oa/ui/key_editor/screen.hpp"

#include "layout_question.hpp"
#include "list_geom.hpp"
#include "menu_geom.hpp"
#include "screen_controls.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/keys.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/question_input.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace oa::ui::key_editor {
namespace keys = oa::ui::key_bindings;
namespace acts = oa::data::input_actions;

namespace {

/// A result that lays the screen out again.
///
/// @return the result
EditorResult redrawn() {
    EditorResult result;
    result.redraw = true;
    return result;
}

/// Asks the host something, and lays the screen out again when a menu closed.
///
/// @param action what the host is to do
/// @param id the layout, or "duplicate" or "rename"
/// @param draw true when the screen changed as well
/// @return the result
EditorResult asked(EditorAction action, std::string id, bool draw) {
    EditorResult result;
    result.action = action;
    result.id = std::move(id);
    result.redraw = draw;
    return result;
}

void focus_on(ScreenState& state, kit::ControlId id);
void open_prompt(ScreenState& state, Prompt which);

/// Leaves the editor, asking first while the draft differs from what was
/// opened: the close question offers Save, Discard and Keep editing, Save
/// left out while a clash holds it back. Its focus starts on Save, or on
/// Keep editing when Save is left out.
///
/// @param editor the model
/// @param[in,out] state the prompt
/// @return cancel, or the question shown
EditorResult leave(const Editor& editor, ScreenState& state) {
    if (editor.unsaved() == 0)
        return asked(EditorAction::cancel, {}, false);
    open_prompt(state, Prompt::leave);
    focus_on(state, editor.can_save() ? controls::leave_save : controls::leave_keep);
    return redrawn();
}

/// True when the list shows Large's nav, wherever the nav is scrolled to.
///
/// @param list the display list
/// @return true when one of its entries is in view
bool nav_shown(const kit::DisplayList& list) {
    return std::any_of(list.controls.begin(), list.controls.end(), [](const kit::Control& control) {
        return control.id >= controls::nav_first && control.id < controls::row_first;
    });
}

/// True at Compact, where the filters live in the category menu and there is no nav.
///
/// @param list the display list
/// @return true at Compact, including its details page
bool compact_list(const kit::DisplayList& list) {
    return kit::control_of(list, controls::filter_all) == nullptr && !nav_shown(list);
}

/// The size class the list was laid out for, read from which controls it has.
///
/// @param list the display list
/// @return the class
kit::SizeClass size_of(const kit::DisplayList& list) {
    if (nav_shown(list))
        return kit::SizeClass::large;
    if (kit::control_of(list, controls::filter_all) != nullptr)
        return kit::SizeClass::regular;
    return kit::SizeClass::compact;
}

/// How far two columns or rows are, as a positive distance.
///
/// @param from one coordinate
/// @param to the other
/// @return the distance, in points
int32_t apart(int32_t from, int32_t to) {
    const int32_t delta = from - to;
    return delta < 0 ? -delta : delta;
}

/// True when a control id is one item of the open menu.
///
/// @param id the control
/// @return true for a menu item
bool menu_item(kit::ControlId id) {
    // Find by key's rows start at find_row_first. A menu item stays below that.
    return id >= controls::menu_first && id < controls::find_row_first;
}

/// True when a control id removes one chord in the details.
///
/// @param id the control
/// @return true for a remove control
bool chord_remove(kit::ControlId id) {
    return id >= controls::chord_first && id < controls::chord_row_first;
}

/// True when a control id is a chord Enter changes.
///
/// @param id the control
/// @return true for a chord that is not a fixed Escape
bool chord_row(kit::ControlId id) {
    return id >= controls::chord_row_first && id < controls::menu_first;
}

/// True when a control id is one of the details' own controls.
///
/// @param id the control
/// @return true for Latch, Hold, Reset, a chord, + Add a key, More options or Settle…
bool detail_control(kit::ControlId id) {
    return id == controls::detail_latch || id == controls::detail_confirm ||
           id == controls::detail_reset || id == controls::detail_add ||
           id == controls::detail_find || id == controls::detail_more ||
           id == controls::card_settle || chord_remove(id) || chord_row(id);
}

void close_prompt(ScreenState& state);
void open_share(Editor& editor, ScreenState& state);
void open_layout_question(const Editor& editor, ScreenState& state, Prompt which);
EditorResult answer_layout_question(Editor& editor, ScreenState& state);
void open_import(ScreenState& state);
void focus_finished(const Editor& editor, ScreenState& state);
bool start_capture(const Editor& editor, ScreenState& state, std::optional<std::size_t> replacing);
void start_finding(ScreenState& state);
EditorResult confirm_clash(Editor& editor, ScreenState& state);
EditorResult leave_page(ScreenState& state);
EditorResult open_settle(Editor& editor, ScreenState& state);
EditorResult choose_found(Editor& editor, ScreenState& state, std::size_t index);
void show_view(Editor& editor, ScreenState& state, View shown);
void find_on_keyboard(const Editor& editor, ScreenState& state);
EditorResult press_picture_key(Editor& editor, ScreenState& state, std::string code);
EditorResult press_card_button(Editor& editor, ScreenState& state, bool use);
EditorResult press_mouse_button(Editor& editor, ScreenState& state, int index);
EditorResult press_mouse_row(Editor& editor, ScreenState& state, int index);
EditorResult move_key(ScreenState& state, const kit::DisplayList& list, kit::Key pressed);
kit::ControlId key_control(const ScreenState& state, std::string_view code);
std::string code_of_key(const ScreenState& state, kit::ControlId id);
bool in_keyboard_well(const kit::DisplayList& list, kit::Point at);
int32_t keyboard_scroll_limit(const kit::DisplayList& list);
EditorResult finish_apply(Editor& editor, ScreenState& state, ClashChoice choice);
EditorResult press_ok(Editor& editor, ScreenState& state);

/// The first details control in Tab's order.
///
/// @param list the display list
/// @return the control, or none
kit::ControlId first_detail(const kit::DisplayList& list) {
    for (const kit::ControlId id : list.tab_order) {
        if (detail_control(id))
            return id;
    }
    return kit::no_control;
}

/// Tells whether Left goes from one of the details' controls to the list beside
/// them: none of theirs lies in line to its left. The kit alone would search
/// all the details first, and go down to one that only ends further left.
///
/// @param list the display list
/// @param aimed the control with the focus
/// @return true when the list takes the focus
bool left_to_list(const kit::DisplayList& list, kit::ControlId aimed) {
    const kit::Control* from = kit::control_of(list, aimed);
    if (!detail_control(aimed) || from == nullptr || from->steps ||
        kit::control_of(list, controls::list) == nullptr)
        return false;
    const kit::Control* next =
        kit::control_of(list, kit::focus_toward(list, aimed, kit::Direction::left));
    return next == nullptr || !detail_control(next->id) ||
           next->rect.y >= from->rect.y + from->rect.height ||
           next->rect.y + next->rect.height <= from->rect.y;
}

/// The filter a menu item names.
///
/// @param id the item's id
/// @return the filter; All when the id is not one of the five
Filter filter_named(std::string_view id) {
    if (id == "changed")
        return Filter::changed;
    if (id == "clashes")
        return Filter::clashes;
    if (id == "unbound")
        return Filter::unbound;
    if (id == "latchable")
        return Filter::latchable;
    return Filter::all;
}

/// The list's scroll area, from the slots and the list control.
///
/// @param editor the editor
/// @param state the scroll
/// @param list the display list
/// @return the area; none while the list is not shown
std::optional<kit::ScrollArea>
list_area(const Editor& editor, const ScreenState& state, const kit::DisplayList& list) {
    const kit::Control* port = kit::control_of(list, controls::list);
    if (port == nullptr || port->rect.height <= 0)
        return std::nullopt;
    const std::vector<Slot> slots = list_slots(editor, state);
    const int32_t row_h = list_row_height(size_of(list));
    const int32_t content = static_cast<int32_t>(slots.size()) * row_h;
    kit::ScrollArea area;
    area.view = port->rect;
    if (const kit::Control* bar = kit::control_of(list, controls::list_bar))
        area.well = bar->rect;
    area.content_height = content;
    area.limit = std::max(content - port->rect.height, int32_t{0});
    area.offset = std::clamp(state.list_scroll, int32_t{0}, area.limit);
    return area;
}

/// A pane that scrolls, named as its scroll bar is.
using Pane = ScreenState::Bar;

/// Returns the offset to change, releasing the menu mark that holds a row in view.
///
/// @param[in,out] state the screen's state
/// @param pane the pane; the list for none
/// @return the offset in menu entries or, for other panes, points
int32_t& scroll_of(ScreenState& state, Pane pane) noexcept {
    switch (pane) {
    case Pane::details:
        return state.details_scroll;
    case Pane::nav:
        return state.nav_scroll;
    case Pane::mouse:
        return state.mouse_scroll;
    case Pane::keys:
        return state.key_list_scroll;
    case Pane::menu:
        state.menu_marked = -1;
        return state.menu_first;
    case Pane::list:
    case Pane::none:
        break;
    }
    return state.list_scroll;
}

/// The control of a pane's scroll bar.
///
/// @param pane the pane
/// @return the bar's number; no_control for none
kit::ControlId bar_of(Pane pane) noexcept {
    switch (pane) {
    case Pane::list:
        return controls::list_bar;
    case Pane::details:
        return controls::details_bar;
    case Pane::nav:
        return controls::nav_bar;
    case Pane::mouse:
        return controls::mouse_table_bar;
    case Pane::keys:
        return controls::key_list_bar;
    case Pane::menu:
    case Pane::none:
        break;
    }
    return kit::no_control;
}

/// The pane whose scroll bar a control is.
///
/// @param id the control
/// @return the pane; none when it is not a bar
Pane pane_of_bar(kit::ControlId id) noexcept {
    for (const Pane pane : {Pane::list, Pane::details, Pane::nav, Pane::mouse, Pane::keys}) {
        if (bar_of(pane) == id)
            return pane;
    }
    return Pane::none;
}

/// A pane's scroll area.
///
/// @param editor the list's content and the nav's
/// @param state the scroll
/// @param list the display list
/// @param pane the pane
/// @return the area; none while the pane is not shown or does not scroll
std::optional<kit::ScrollArea>
pane_area(const Editor& editor, const ScreenState& state, const kit::DisplayList& list, Pane pane) {
    if (pane == Pane::none)
        return std::nullopt;
    if (pane == Pane::list)
        return list_area(editor, state, list);
    if (pane == Pane::menu) {
        // The kit draws the bar inside the menu. Its thumb measures entries,
        // including headings, even when their heights differ.
        for (const kit::Item& item : list.items) {
            const auto* menu = std::get_if<kit::ChoiceMenuLook>(&item.look);
            if (menu == nullptr)
                continue;
            kit::ScrollArea area;
            area.view.height = static_cast<int32_t>(menu->shown.size());
            area.content_height = menu->total;
            area.limit = menu->total - area.view.height;
            area.offset = menu->first;
            const int32_t width = kit::metrics_of(size_of(list)).scroll_thumb_width;
            area.well = {
                item.rect.x + item.rect.width - width, item.rect.y, width, item.rect.height
            };
            return area;
        }
        return std::nullopt;
    }
    // The layout leaves the content's height in the bar's group.
    const kit::Control* bar = kit::control_of(list, bar_of(pane));
    if (bar == nullptr || bar->rect.height <= 0)
        return std::nullopt;
    kit::ScrollArea area;
    area.well = bar->rect;
    area.view = {bar->rect.x - 1, bar->rect.y, 1, bar->rect.height};
    area.content_height = bar->group;
    area.limit = std::max(bar->group - bar->rect.height, int32_t{0});
    int32_t offset = 0;
    if (pane == Pane::nav)
        offset = state.nav_scroll >= 0
                     ? state.nav_scroll
                     : nav_first_shown(
                           state, editor.categories(), bar->rect.height / large_nav_row_height
                       ) * large_nav_row_height;
    else if (pane == Pane::details)
        offset = state.details_scroll;
    else
        offset = pane == Pane::mouse ? state.mouse_scroll : state.key_list_scroll;
    area.offset = std::clamp(offset, int32_t{0}, area.limit);
    return area;
}

/// True when a point is over details that scroll: beside their bar, right of
/// the list where one is shown.
///
/// @param list the display list
/// @param at the point
/// @return true when a turn of the wheel there is the details'
bool over_details(const kit::DisplayList& list, kit::Point at) {
    const kit::Control* bar = kit::control_of(list, controls::details_bar);
    if (bar == nullptr)
        return false;
    const kit::Control* rows = kit::control_of(list, controls::list);
    const int32_t left = rows != nullptr ? rows->rect.x + rows->rect.width : 0;
    const kit::Rect pane{left, bar->rect.y, bar->rect.x + bar->rect.width - left, bar->rect.height};
    return kit::contains(pane, at);
}

/// The pane under a point: the list, or a pane whose bar shows it scrolls.
///
/// @param list the display list
/// @param at the point
/// @return the pane; none where nothing scrolls
Pane pane_at(const kit::DisplayList& list, kit::Point at) {
    const auto on = [&](kit::ControlId id) {
        const kit::Control* control = kit::control_of(list, id);
        return control != nullptr && kit::contains(control->rect, at);
    };
    if (on(controls::list) || on(controls::list_bar))
        return Pane::list;
    if (over_details(list, at))
        return Pane::details;
    if (on(controls::mouse_table) || on(controls::mouse_table_bar))
        return Pane::mouse;
    if (on(controls::key_list) || on(controls::key_list_bar))
        return Pane::keys;
    const kit::ControlId under = kit::hit(list, at);
    if (under == controls::nav_bar || (under >= controls::nav_first && under < controls::row_first))
        return Pane::nav;
    return Pane::none;
}

/// Holds a scroll bar, or jumps its thumb when the press missed it.
///
/// @param[in,out] state the screen's state
/// @param editor the list's content
/// @param list the display list
/// @param pane the pane whose bar it is
/// @param at the pointer
/// @return true when the bar is held
bool take_bar(
    ScreenState& state, const Editor& editor, const kit::DisplayList& list, Pane pane, kit::Point at
) {
    const std::optional<kit::ScrollArea> area = pane_area(editor, state, list, pane);
    if (!area || area->limit <= 0 || area->well.height <= 0)
        return false;
    if (pane == Pane::menu && !kit::contains(area->well, at))
        return false;
    const int32_t least = kit::metrics_of(size_of(list)).least_thumb_height;
    const kit::Rect thumb = area->thumb(least);
    state.bar = pane;
    state.interaction.pressed = kit::no_control;
    if (kit::contains(thumb, at)) {
        state.bar_grab = at.y - thumb.y;
    } else {
        state.bar_grab = thumb.height / 2;
        scroll_of(state, pane) = area->offset_at(at.y - state.bar_grab, least);
    }
    return true;
}

/// Drags the held scroll bar.
///
/// @param[in,out] state the screen's state
/// @param editor the list's content
/// @param list the display list
/// @param at the pointer
/// @return true when the offset moved
bool move_bar(
    ScreenState& state, const Editor& editor, const kit::DisplayList& list, kit::Point at
) {
    const std::optional<kit::ScrollArea> area = pane_area(editor, state, list, state.bar);
    if (!area)
        return false;
    const int32_t least = kit::metrics_of(size_of(list)).least_thumb_height;
    const int32_t next = area->offset_at(at.y - state.bar_grab, least);
    if (next == area->offset)
        return false;
    scroll_of(state, state.bar) = next;
    return true;
}

/// Puts the focus on a control and shows it. The details scroll to one of
/// theirs.
///
/// @param[in,out] state the screen's state
/// @param id the control
void focus_on(ScreenState& state, kit::ControlId id) {
    state.interaction.focused = id;
    state.interaction.focus_shown = true;
    state.interaction.pointer_hid_ring = false;
    state.reveal_focus = true;
}

/// Puts the focus on a chord of the chosen action, or on + Add a key.
///
/// @param[in,out] state the focus
/// @param at the chord's place, from 0; none for + Add a key
void focus_chord(ScreenState& state, std::optional<std::size_t> at) {
    focus_on(
        state,
        at ? controls::chord_row_first + static_cast<kit::ControlId>(*at) : controls::detail_add
    );
}

/// Shows a prompt over the screen, and keeps what had the focus for when it
/// closes.
///
/// @param[in,out] state the prompt
/// @param which the prompt
void open_prompt(ScreenState& state, Prompt which) {
    if (state.prompt == Prompt::none)
        state.prompt_opener = state.interaction.focused;
    state.menu = Menu::none;
    state.prompt = which;
}

/// Scrolls the list so one slot is wholly in view.
///
/// @param[in,out] state the scroll
/// @param editor the slots
/// @param list the display list
/// @param slot the slot's place, from 0
void reveal_slot(
    ScreenState& state, const Editor& editor, const kit::DisplayList& list, int32_t slot
) {
    const std::optional<kit::ScrollArea> area = list_area(editor, state, list);
    if (!area)
        return;
    const int32_t row_h = list_row_height(size_of(list));
    if (row_h <= 0)
        return;
    const int32_t top = slot * row_h;
    int32_t offset = area->offset;
    if (top < offset)
        offset = top;
    else if (top + row_h > offset + area->view.height)
        offset = top + row_h - area->view.height;
    state.list_scroll = std::clamp(offset, int32_t{0}, area->limit);
}

/// Moves the chosen row and keeps the focus on the list.
///
/// @param[in,out] state the chosen row and the scroll
/// @param editor the rows
/// @param list the display list
/// @param step how many rows to move; ignored for home and end
/// @param home true to go to the first row
/// @param end true to go to the last row
/// @return true when the chosen row or the scroll changed
bool move_row(
    ScreenState& state,
    const Editor& editor,
    const kit::DisplayList& list,
    int32_t step,
    bool home,
    bool end
) {
    const std::vector<Slot> slots = list_slots(editor, state);
    std::vector<int32_t> rows;
    int32_t current = -1;
    for (int32_t index = 0; index < static_cast<int32_t>(slots.size()); ++index) {
        if (slots[static_cast<std::size_t>(index)].kind != Slot::Kind::row)
            continue;
        if (slots[static_cast<std::size_t>(index)].id == state.selected)
            current = static_cast<int32_t>(rows.size());
        rows.push_back(index);
    }
    if (rows.empty())
        return false;
    const int32_t last = static_cast<int32_t>(rows.size()) - 1;
    int32_t next = current;
    if (home)
        next = 0;
    else if (end)
        next = last;
    else if (current < 0)
        next = step < 0 ? last : 0;
    else
        next = std::clamp(current + step, int32_t{0}, last);
    const int32_t slot = rows[static_cast<std::size_t>(next)];
    const std::string id = slots[static_cast<std::size_t>(slot)].id;
    state.selected = id;
    focus_on(state, controls::list);
    reveal_slot(state, editor, list, slot);
    return true;
}

/// How many rows the list shows, at least one.
///
/// @param editor the list
/// @param state the scroll
/// @param list the display list
/// @return the rows
int32_t rows_shown(const Editor& editor, const ScreenState& state, const kit::DisplayList& list) {
    const std::optional<kit::ScrollArea> area = list_area(editor, state, list);
    const int32_t row_h = list_row_height(size_of(list));
    if (!area || row_h <= 0)
        return 1;
    return std::max(area->view.height / row_h, int32_t{1});
}

/// Closes the open menu.
///
/// @param[in,out] state the screen's state
void close_menu(ScreenState& state) {
    state.menu = Menu::none;
    state.menu_marked = -1;
    state.menu_first = 0;
    if (state.bar == Pane::menu)
        state.bar = Pane::none;
}

/// Keeps the marked menu item among the items the menu shows.
///
/// @param[in,out] state the menu
/// @param entries the menu
/// @param list the display list, for the size class
void show_marked(
    ScreenState& state, const std::vector<MenuEntry>& entries, const kit::DisplayList& list
) {
    const kit::SizeClass size_class = size_of(list);
    const kit::Metrics& metrics = kit::metrics_of(size_class);
    const int32_t shown =
        std::max(menu_rows_that_fit(metrics, entries, menu_room(metrics, size_class)), int32_t{1});
    const int32_t count = static_cast<int32_t>(entries.size());
    const int32_t last_first = std::max(count - shown, int32_t{0});
    if (state.menu_marked < state.menu_first)
        state.menu_first = std::max(state.menu_marked, int32_t{0});
    if (state.menu_marked >= state.menu_first + shown)
        state.menu_first = state.menu_marked - shown + 1;
    state.menu_first = std::clamp(state.menu_first, int32_t{0}, last_first);
}

/// The choices a menu offers, skipping dividers.
///
/// @param entries the menu
/// @return each choice's place, from 0
std::vector<int32_t> choice_places(const std::vector<MenuEntry>& entries) {
    std::vector<int32_t> places;
    for (int32_t index = 0; index < static_cast<int32_t>(entries.size()); ++index) {
        if (entries[static_cast<std::size_t>(index)].kind != MenuKind::divider)
            places.push_back(index);
    }
    return places;
}

/// What choosing one menu item does.
///
/// @param[in,out] editor the model
/// @param[in,out] state the screen's state
/// @param entry the item
/// @return what the host is to do
EditorResult choose_entry(Editor& editor, ScreenState& state, const MenuEntry& entry) {
    if (entry.kind == MenuKind::divider)
        return {};
    if (entry.kind == MenuKind::clone || entry.kind == MenuKind::describe) {
        close_menu(state);
        open_layout_question(
            editor, state, entry.kind == MenuKind::clone ? Prompt::clone : Prompt::describe
        );
        return redrawn();
    }
    if (entry.kind == MenuKind::layout_id) {
        if (entry.id != editor.layout_id() && editor.unsaved() > 0) {
            close_menu(state);
            return asked(EditorAction::ask_keep_changes, entry.id, true);
        }
        if (entry.id != editor.layout_id())
            editor.choose_layout(entry.id, KeepChanges::keep);
        close_menu(state);
        state.list_scroll = 0;
        return redrawn();
    }
    if (entry.kind == MenuKind::category) {
        if (entry.id.rfind("heading.", 0) != 0) {
            state.category = entry.id;
            state.list_scroll = 0;
        }
        close_menu(state);
        return redrawn();
    }
    if (entry.kind == MenuKind::filter) {
        state.filter = filter_named(entry.id);
        state.list_scroll = 0;
        close_menu(state);
        return redrawn();
    }
    if (entry.kind == MenuKind::restore) {
        editor.restore_defaults();
        close_menu(state);
        state.list_scroll = 0;
        return redrawn();
    }
    if (entry.kind == MenuKind::share) {
        close_menu(state);
        open_share(editor, state);
        return redrawn();
    }
    if (entry.kind == MenuKind::paste) {
        close_menu(state);
        return asked(EditorAction::read_clipboard, {}, true);
    }
    if (entry.kind == MenuKind::import) {
        close_menu(state);
        open_import(state);
        return asked(EditorAction::prepare_import, {}, true);
    }
    if (entry.kind == MenuKind::shape) {
        if (entry.id == "system") {
            state.shape = state.system_shape;
            state.shape_from_system = true;
        } else if (entry.id == "iso") {
            state.shape = kit::KeyboardShape::iso;
            state.shape_from_system = false;
        } else if (entry.id == "jis") {
            state.shape = kit::KeyboardShape::jis;
            state.shape_from_system = false;
        } else {
            state.shape = kit::KeyboardShape::ansi;
            state.shape_from_system = false;
        }
        close_menu(state);
        return redrawn();
    }
    close_menu(state);
    return redrawn();
}

/// Chooses the menu item a control id names.
///
/// @param[in,out] editor the model
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the item's control
/// @return what the host is to do
EditorResult choose_menu_id(
    Editor& editor, ScreenState& state, const kit::DisplayList& list, kit::ControlId id
) {
    const std::vector<MenuEntry> entries =
        menu_entries(editor, state.menu, state, compact_list(list));
    const auto index = static_cast<std::size_t>(id - controls::menu_first);
    if (index >= entries.size())
        return {};
    return choose_entry(editor, state, entries[index]);
}

/// Opens a menu, or closes it when that menu is already open.
///
/// @param[in,out] state the screen's state
/// @param editor which item is chosen
/// @param list the display list
/// @param menu which menu
void toggle_menu(
    ScreenState& state, const Editor& editor, const kit::DisplayList& list, Menu menu
) {
    if (state.menu == menu) {
        close_menu(state);
        return;
    }
    state.menu = menu;
    state.menu_wheel = {};
    const std::vector<MenuEntry> entries = menu_entries(editor, menu, state, compact_list(list));
    state.menu_marked = menu_chosen(editor, menu, state, entries);
    if (state.menu_marked < 0) {
        const std::vector<int32_t> places = choice_places(entries);
        state.menu_marked = places.empty() ? -1 : places.front();
    }
    state.menu_first = 0;
    show_marked(state, entries, list);
}

/// The control a press is on, when it is the field that opened the menu.
///
/// @param menu which menu
/// @param id the control
/// @return true for that field
bool menu_opener(Menu menu, kit::ControlId id) {
    if (menu == Menu::layout)
        return id == controls::layout_choice;
    if (menu == Menu::category)
        return id == controls::category;
    if (menu == Menu::more)
        return id == controls::more;
    if (menu == Menu::shape)
        return id == controls::keyboard_shape;
    return false;
}

/// Acts on a control the pointer or a key chose.
///
/// @param[in,out] editor the model
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the control
/// @return what the host is to do
EditorResult
activate(Editor& editor, ScreenState& state, const kit::DisplayList& list, kit::ControlId id) {
    if (menu_item(id))
        return choose_menu_id(editor, state, list, id);
    if (id == controls::view_list || id == controls::view_keyboard || id == controls::view_mouse) {
        View shown = View::list;
        if (id == controls::view_keyboard)
            shown = View::keyboard;
        else if (id == controls::view_mouse)
            shown = View::mouse;
        show_view(editor, state, shown);
        return redrawn();
    }
    if (id == controls::layer_none || id == controls::layer_shift || id == controls::layer_ctrl ||
        id == controls::layer_alt || id == controls::layer_cmd) {
        uint8_t layer = 0;
        if (id == controls::layer_shift)
            layer = keys::Modifier::shift;
        else if (id == controls::layer_ctrl)
            layer = keys::Modifier::ctrl;
        else if (id == controls::layer_alt)
            layer = keys::Modifier::alt;
        else if (id == controls::layer_cmd)
            layer = keys::Modifier::meta;
        state.layer = layer;
        state.menu = Menu::none;
        focus_on(state, id);
        return redrawn();
    }
    if (id == controls::keyboard_shape) {
        toggle_menu(state, editor, list, Menu::shape);
        return redrawn();
    }
    if (id == controls::scheme_right || id == controls::scheme_left) {
        editor.set_scheme(
            id == controls::scheme_left ? keys::PointerScheme::left_click
                                        : keys::PointerScheme::right_click
        );
        focus_on(state, id);
        return redrawn();
    }
    if (id == controls::detail_find) {
        find_on_keyboard(editor, state);
        return redrawn();
    }
    if (id == controls::find) {
        start_finding(state);
        return redrawn();
    }
    if (id == controls::find_close) {
        close_prompt(state);
        return redrawn();
    }
    if (id >= controls::find_row_first && id < controls::keyboard_first)
        return choose_found(editor, state, static_cast<std::size_t>(id - controls::find_row_first));
    if (id == controls::undo) {
        if (!editor.undo())
            return {};
        state.details_scroll = 0;
        return redrawn();
    }
    if (id == controls::detail_more) {
        state.details_more = !state.details_more;
        return redrawn();
    }
    if (id == controls::capture_more) {
        state.capture_more = !state.capture_more;
        return redrawn();
    }
    if (id == controls::show_as_list) {
        state.keys_as_list = !state.keys_as_list;
        state.key_list_scroll = 0;
        focus_on(state, controls::show_as_list);
        return redrawn();
    }
    if (id == controls::card_change || id == controls::card_use)
        return press_card_button(editor, state, id == controls::card_use);
    if (id >= controls::keyboard_first && id < controls::mouse_first) {
        const std::string code = code_of_key(state, id);
        if (code.empty())
            return {};
        return press_picture_key(editor, state, code);
    }
    if (id >= controls::mouse_first && id < controls::mouse_table_first)
        return press_mouse_button(editor, state, static_cast<int>(id - controls::mouse_first));
    if (id >= controls::mouse_table_first && id < controls::mouse_table)
        return press_mouse_row(editor, state, static_cast<int>(id - controls::mouse_table_first));
    if (id == controls::layout_choice) {
        toggle_menu(state, editor, list, Menu::layout);
        return redrawn();
    }
    if (id == controls::category) {
        toggle_menu(state, editor, list, Menu::category);
        return redrawn();
    }
    if (id == controls::more) {
        toggle_menu(state, editor, list, Menu::more);
        return redrawn();
    }
    if (id == controls::filter_all || id == controls::filter_changed ||
        id == controls::filter_clashes || id == controls::filter_unbound ||
        id == controls::filter_latchable) {
        if (id == controls::filter_all)
            state.filter = Filter::all;
        else if (id == controls::filter_changed)
            state.filter = Filter::changed;
        else if (id == controls::filter_clashes)
            state.filter = Filter::clashes;
        else if (id == controls::filter_unbound)
            state.filter = Filter::unbound;
        else
            state.filter = Filter::latchable;
        state.list_scroll = 0;
        // The pills are one Tab stop: the one in use keeps it.
        state.interaction.focused = id;
        return redrawn();
    }
    if (id >= controls::nav_first && id < controls::row_first) {
        const std::vector<CategoryEntry> categories = editor.categories();
        const auto index = static_cast<std::size_t>(id - controls::nav_first);
        if (index < categories.size() && categories[index].id.rfind("heading.", 0) != 0) {
            // The nav stays where it is under the pointer.
            if (const std::optional<kit::ScrollArea> nav =
                    pane_area(editor, state, list, Pane::nav))
                state.nav_scroll = nav->offset;
            state.category = categories[index].id;
            state.list_scroll = 0;
            // The nav is one Tab stop: the category in use keeps it.
            state.interaction.focused = id;
        }
        return redrawn();
    }
    if (id == controls::number_keys) {
        editor.set_number_keys(!editor.number_keys());
        return redrawn();
    }
    if (id >= controls::row_first && id < controls::chord_first) {
        const std::vector<Slot> slots = list_slots(editor, state);
        const auto index = static_cast<std::size_t>(id - controls::row_first);
        if (index < slots.size() && slots[index].kind == Slot::Kind::row) {
            state.selected = slots[index].id;
            state.details_scroll = 0;
            focus_on(state, controls::list);
            // Compact has no details beside the list: the press opens their page.
            if (compact_list(list)) {
                state.details_page = true;
                state.page_pressed = true;
            }
        }
        return redrawn();
    }
    if (chord_remove(id)) {
        editor.remove_chord(state.selected, static_cast<std::size_t>(id - controls::chord_first));
        return redrawn();
    }
    if (id == controls::detail_latch) {
        const Details action = editor.details(state.selected);
        if (action.latch_offered)
            editor.set_latch(state.selected, !action.latch_on);
        return redrawn();
    }
    if (id == controls::detail_confirm) {
        const Details action = editor.details(state.selected);
        if (action.confirm_offered)
            editor.set_confirm(state.selected, !action.confirm_on);
        return redrawn();
    }
    if (id == controls::detail_reset) {
        editor.reset_action(state.selected);
        return redrawn();
    }
    if (id == controls::restore) {
        editor.restore_defaults();
        state.list_scroll = 0;
        return redrawn();
    }
    if (id == controls::import_keys) {
        open_import(state);
        return asked(EditorAction::prepare_import, {}, true);
    }
    if (id == controls::share_keys) {
        open_share(editor, state);
        return redrawn();
    }
    if (id == controls::paste_keys)
        return asked(EditorAction::read_clipboard, {}, true);
    if (id == controls::share_name) {
        focus_on(state, controls::share_name);
        return redrawn();
    }
    if (id == controls::share_copy)
        return asked(EditorAction::copy_text, {}, false);
    if (id == controls::share_save) {
        const std::optional<std::string> folded = share_id(editor);
        if (!folded)
            return {};
        return asked(EditorAction::save_share, *folded, false);
    }
    if (id == controls::share_open)
        return asked(EditorAction::open_share_folder, {}, false);
    if (id == controls::layout_name_field || id == controls::layout_description_field) {
        focus_on(state, id);
        return redrawn();
    }
    if (id == controls::layout_ok)
        return answer_layout_question(editor, state);
    if (id == controls::layout_cancel || id == controls::share_close ||
        id == controls::paste_cancel || id == controls::import_cancel) {
        close_prompt(state);
        return redrawn();
    }
    if (id == controls::paste_apply) {
        if (state.paste.changes == 0)
            return {};
        apply_paste(editor, state.paste);
        close_prompt(state);
        return redrawn();
    }
    if (id == controls::import_apply) {
        if (state.importing.differ == 0)
            return {};
        state.importing.date = state.import_date;
        apply_import(editor, state.importing);
        close_prompt(state);
        return redrawn();
    }
    if (id == controls::import_eye || id == controls::import_tdraw ||
        id == controls::import_ddraw || id == controls::import_choose) {
        std::string which = "choose";
        if (id == controls::import_eye)
            which = "eye";
        else if (id == controls::import_tdraw)
            which = "tdraw";
        else if (id == controls::import_ddraw)
            which = "ddraw";
        return asked(EditorAction::read_import, std::move(which), true);
    }
    if (id == controls::back)
        return leave_page(state);
    if (id == controls::cancel || id == controls::close_mark)
        return leave(editor, state);
    if (id == controls::leave_save) {
        // Save writes the draft and closes; a failed write leaves the editor
        // open under the host's notice.
        if (!editor.can_save())
            return {};
        close_prompt(state);
        return asked(EditorAction::save, {}, true);
    }
    if (id == controls::leave_discard) {
        close_prompt(state);
        return asked(EditorAction::cancel, {}, false);
    }
    if (id == controls::leave_keep) {
        close_prompt(state);
        return redrawn();
    }
    if (id == controls::save) {
        if (!editor.can_save())
            return {};
        return asked(EditorAction::save, {}, false);
    }
    if (id == controls::detail_add) {
        if (state.selected.empty() || state.prompt != Prompt::none)
            return {};
        const Details action = editor.details(state.selected);
        if (action.read_only || action.chords.size() >= 4)
            return {};
        start_capture(editor, state, std::nullopt);
        return redrawn();
    }
    if (chord_row(id)) {
        const auto at = static_cast<std::size_t>(id - controls::chord_row_first);
        const Details action = editor.details(state.selected);
        if (at >= action.chords.size() || action.chords[at].fixed)
            return {};
        start_capture(editor, state, at);
        return redrawn();
    }
    if (id == controls::capture_cancel || id == controls::clash_cancel) {
        close_prompt(state);
        return redrawn();
    }
    if (id == controls::capture_ok)
        return press_ok(editor, state);
    // An outcome is only marked. The confirm button applies it.
    if (id == controls::clash_replace || id == controls::card_here) {
        state.outcome = 0;
        focus_on(state, id);
        return redrawn();
    }
    if (id == controls::clash_swap || id == controls::card_there) {
        state.outcome = 1;
        focus_on(state, id);
        return redrawn();
    }
    if (id == controls::clash_confirm)
        return confirm_clash(editor, state);
    if (id == controls::clash_another) {
        if (state.settling) {
            const std::string here = state.pending_clash.a;
            const keys::Chord chord = state.pending_clash.chord;
            close_prompt(state);
            state.selected = here;
            const std::optional<std::size_t> at = index_of_chord(editor, here, chord);
            if (!at)
                return redrawn();
            start_capture(editor, state, at);
            return redrawn();
        }
        // Back to the capture: the same action, listening again.
        state.prompt = Prompt::capture;
        state.pending_clash = {};
        state.outcome = 0;
        state.outcomes.clear();
        state.capture.chord.reset();
        state.capture.state = CaptureState::waiting;
        state.capture.escape_down_ms = 0;
        state.capture.held_modifiers = 0;
        focus_on(state, controls::capture_cancel);
        return redrawn();
    }
    if (id == controls::capture_means) {
        set_means(
            state.capture,
            editor,
            state.capture.means == acts::By::place ? acts::By::letter : acts::By::place
        );
        focus_on(state, controls::capture_means);
        return redrawn();
    }
    if (id == controls::capture_press || id == controls::capture_double ||
        id == controls::capture_hold) {
        keys::Gesture gesture = keys::Gesture::press;
        if (id == controls::capture_double)
            gesture = keys::Gesture::double_press;
        else if (id == controls::capture_hold)
            gesture = keys::Gesture::hold;
        set_gesture(state.capture, editor, gesture);
        focus_finished(editor, state);
        return redrawn();
    }
    if (id == controls::card_settle)
        return open_settle(editor, state);
    if (id == controls::search) {
        focus_on(state, controls::search);
        return redrawn();
    }
    if (id == controls::list) {
        focus_on(state, controls::list);
        return redrawn();
    }
    return {};
}

/// Leaves Compact's details page. The keys are on the list again, whose row
/// stays chosen.
///
/// @param[in,out] state the page and the focus
/// @return what the host is to do
EditorResult leave_page(ScreenState& state) {
    state.details_page = false;
    state.interaction.focused = controls::list;
    return redrawn();
}

/// Enter or Space on the list: Compact's details page, on its first control,
/// or the details' first control.
///
/// @param[in,out] state the page or the focus
/// @param list the display list
/// @return what the host is to do
EditorResult open_details(ScreenState& state, const kit::DisplayList& list) {
    if (compact_list(list)) {
        state.details_page = true;
        state.details_scroll = 0;
        focus_on(state, controls::back);
        return redrawn();
    }
    const kit::ControlId detail = first_detail(list);
    if (detail == kit::no_control)
        return {};
    focus_on(state, detail);
    return redrawn();
}

/// A key on the open menu: the arrows, Home, End, Page, Enter, Space and Escape.
///
/// @param[in,out] editor the model
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param pressed the key
/// @return what the host is to do
EditorResult
menu_key(Editor& editor, ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    if (pressed == kit::Key::escape) {
        close_menu(state);
        return redrawn();
    }
    const std::vector<MenuEntry> entries =
        menu_entries(editor, state.menu, state, compact_list(list));
    const std::vector<int32_t> places = choice_places(entries);
    if (places.empty())
        return {};
    int32_t current = 0;
    bool found = false;
    for (int32_t index = 0; index < static_cast<int32_t>(places.size()); ++index) {
        if (places[static_cast<std::size_t>(index)] == state.menu_marked) {
            current = index;
            found = true;
        }
    }
    const int32_t last = static_cast<int32_t>(places.size()) - 1;
    if (pressed == kit::Key::enter || pressed == kit::Key::space) {
        if (!found)
            return {};
        return choose_entry(
            editor,
            state,
            entries[static_cast<std::size_t>(places[static_cast<std::size_t>(current)])]
        );
    }
    int32_t next = found ? current : 0;
    if (pressed == kit::Key::home)
        next = 0;
    else if (pressed == kit::Key::end)
        next = last;
    else if (pressed == kit::Key::up)
        next = std::clamp((found ? current : 0) - 1, int32_t{0}, last);
    else if (pressed == kit::Key::down)
        next = std::clamp((found ? current : -1) + 1, int32_t{0}, last);
    else if (pressed == kit::Key::page_up || pressed == kit::Key::page_down) {
        const kit::SizeClass size_class = size_of(list);
        const kit::Metrics& metrics = kit::metrics_of(size_class);
        const int32_t page = std::max(
            menu_rows_that_fit(metrics, entries, menu_room(metrics, size_class)), int32_t{1}
        );
        const int32_t from = found ? current : (pressed == kit::Key::page_down ? -1 : last + 1);
        const int32_t step = pressed == kit::Key::page_down ? page : -page;
        next = std::clamp(from + step, int32_t{0}, last);
    } else {
        return {};
    }
    state.menu_marked = places[static_cast<std::size_t>(next)];
    show_marked(state, entries, list);
    return redrawn();
}

/// Escape: close a menu, clear a search, leave the details page, or leave the editor.
///
/// @param[in,out] editor the model
/// @param[in,out] state the screen's state
/// @return what the host is to do
EditorResult escape_key(Editor& editor, ScreenState& state) {
    if (state.menu != Menu::none) {
        close_menu(state);
        return redrawn();
    }
    if (!state.search.text.empty()) {
        state.search.text.clear();
        state.search.caret = 0;
        state.list_scroll = 0;
        return redrawn();
    }
    if (state.details_page)
        return leave_page(state);
    return leave(editor, state);
}

/// True when the focused control is one of the details.
///
/// @param state the focus
/// @return true when the details should take a stick
bool details_focused(const ScreenState& state) {
    if (state.details_page)
        return true;
    // A focus placed at open, before the ring shows, does not scroll the details.
    if (!state.interaction.focus_shown)
        return false;
    return detail_control(state.interaction.focused);
}

/// Scrolls one pane by the wheel.
///
/// @param[in,out] state the scroll and the carry
/// @param editor the list's content
/// @param list the display list
/// @param pane the pane
/// @param notches the turn
/// @return what the host is to do
EditorResult turn_pane(
    ScreenState& state, const Editor& editor, const kit::DisplayList& list, Pane pane, float notches
) {
    if (!std::isfinite(notches))
        return {};
    const std::optional<kit::ScrollArea> area = pane_area(editor, state, list, pane);
    if (!area || area->limit <= 0)
        return {};
    // A notch is a row, a line of the details, or three of the list of keys.
    const int32_t line = std::max(kit::metrics_of(size_of(list)).small_line, int32_t{1});
    int32_t step = std::max(list_row_height(size_of(list)), int32_t{1});
    kit::WheelCarry* carry = &state.list_wheel;
    if (pane == Pane::menu) {
        step = 1;
        carry = &state.menu_wheel;
    } else if (pane == Pane::details) {
        step = line;
        carry = &state.details_wheel;
    } else if (pane == Pane::nav) {
        step = large_nav_row_height;
        carry = &state.nav_wheel;
    } else if (pane == Pane::mouse) {
        carry = &state.mouse_wheel;
    } else if (pane == Pane::keys) {
        step = line * 3;
        carry = &state.keys_wheel;
    }
    const int32_t next = kit::wheel_offset(*carry, notches, step, area->offset, area->limit);
    if (next == area->offset)
        return {};
    scroll_of(state, pane) = next;
    return redrawn();
}

/// Presses what lies under the pointer. A press outside an open menu closes it.
///
/// @param editor the panes' content
/// @param[in,out] state the press
/// @param list the display list
/// @param at the pointer
/// @param bars whether the press may hold a scroll bar, which a tap never does
/// @return what the host is to do
EditorResult press_at(
    const Editor& editor,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point at,
    bool bars = true
) {
    const kit::ControlId under = kit::hit(list, at);
    if (bars && state.menu != Menu::none && take_bar(state, editor, list, Pane::menu, at))
        return redrawn();
    if (state.menu != Menu::none && !menu_item(under) && !menu_opener(state.menu, under)) {
        close_menu(state);
        return redrawn();
    }
    if (const Pane barred = pane_of_bar(under); barred != Pane::none) {
        if (take_bar(state, editor, list, barred, at))
            return redrawn();
        return {};
    }
    const kit::PointerOutcome pressed = kit::pointer_down(state.interaction, list, at);
    if (under == controls::search)
        focus_on(state, controls::search);
    if (pressed.result == kit::PointerResult::redraw || under == controls::search)
        return redrawn();
    return {};
}

/// Lets go of what was pressed. A control let go where it was pressed acts.
///
/// @param[in,out] editor the model
/// @param[in,out] state the press
/// @param list the display list
/// @param at the pointer
/// @return what the host is to do
EditorResult
release_at(Editor& editor, ScreenState& state, const kit::DisplayList& list, kit::Point at) {
    const kit::PointerOutcome released = kit::pointer_up(state.interaction, list, at);
    if (released.result != kit::PointerResult::activated)
        return released.result == kit::PointerResult::redraw ? redrawn() : EditorResult{};
    return activate(editor, state, list, released.control);
}

/// Presses and lets go of the control a finger tapped, or the nearest one
/// within its reach. A scroll bar is never that control.
///
/// @param[in,out] editor the model
/// @param[in,out] state the press
/// @param list the display list
/// @param finger where the finger went down
/// @param reach how far a control may lie from the finger
/// @return what the host is to do
EditorResult tap_at(
    Editor& editor,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point finger,
    int32_t reach
) {
    if (state.menu != Menu::none) {
        const std::optional<kit::ScrollArea> menu = pane_area(editor, state, list, Pane::menu);
        if (menu && menu->limit > 0 && kit::contains(menu->well, finger))
            return {};
    }
    kit::DisplayList targets = list;
    std::erase_if(targets.controls, [](const kit::Control& control) {
        return pane_of_bar(control.id) != Pane::none;
    });
    const kit::Point tapped = kit::reach(targets, finger, reach).at;
    const EditorResult pressed = press_at(editor, state, targets, tapped, false);
    if (state.interaction.pressed == kit::no_control)
        return pressed;
    return release_at(editor, state, targets, tapped);
}

/// A finger pressed in a pane. A drag scrolls it. A tap presses the control
/// under it, or the nearest one within its reach.
///
/// @param[in,out] editor the model
/// @param[in,out] state the finger
/// @param list the display list
/// @param kind a move, a press or a release
/// @param button the pointer's button
/// @param at the finger
/// @param reach how far a tap may move before it scrolls
/// @return what the host is to do; none when this was not the finger
EditorResult finger_pointer(
    Editor& editor,
    ScreenState& state,
    const kit::DisplayList& list,
    PointerKind kind,
    uint8_t button,
    kit::Point at,
    int32_t reach
) {
    if (kind == PointerKind::down && button == 1) {
        const kit::ControlId under = kit::hit(list, at);
        if (const Pane barred = pane_of_bar(under); barred != Pane::none) {
            if (take_bar(state, editor, list, barred, at))
                return redrawn();
            return {};
        }
        if (state.view == View::keyboard &&
            (!code_of_key(state, under).empty() || in_keyboard_well(list, at))) {
            state.finger = true;
            state.finger_origin = at;
            state.finger_at = at;
            state.finger_moved = false;
            state.finger_pane = Pane::none;
            state.finger_scroll = state.keyboard_scroll;
            state.finger_row = code_of_key(state, under);
            return {};
        }
        state.finger = true;
        state.finger_origin = at;
        state.finger_at = at;
        state.finger_moved = false;
        state.finger_pane = pane_at(list, at);
        if (state.finger_pane == Pane::none)
            state.finger_pane = Pane::details;
        const std::optional<kit::ScrollArea> pressed =
            pane_area(editor, state, list, state.finger_pane);
        state.finger_scroll = pressed ? pressed->offset : 0;
        return {};
    }
    if (!state.finger)
        return {};
    if (kind == PointerKind::move) {
        state.finger_at = at;
        if (apart(at.x, state.finger_origin.x) > reach ||
            apart(at.y, state.finger_origin.y) > reach)
            state.finger_moved = true;
        if (!state.finger_moved)
            return {};
        if (state.view == View::keyboard && in_keyboard_well(list, state.finger_origin)) {
            const int32_t next = std::clamp(
                state.finger_scroll + (state.finger_origin.x - at.x),
                int32_t{0},
                keyboard_scroll_limit(list)
            );
            if (next == state.keyboard_scroll)
                return {};
            state.keyboard_scroll = next;
            return redrawn();
        }
        const std::optional<kit::ScrollArea> area =
            pane_area(editor, state, list, state.finger_pane);
        if (!area)
            return {};
        const int32_t next = std::clamp(
            state.finger_scroll + (state.finger_origin.y - at.y), int32_t{0}, area->limit
        );
        if (next == area->offset)
            return {};
        scroll_of(state, state.finger_pane) = next;
        return redrawn();
    }
    if (kind == PointerKind::up) {
        if (state.view == View::keyboard && in_keyboard_well(list, state.finger_origin)) {
            const bool key_tap = !state.finger_moved;
            const std::string pressed_key = state.finger_row;
            state.finger = false;
            state.finger_moved = false;
            state.finger_row.clear();
            if (!key_tap) {
                state.finger_armed = false;
                return redrawn();
            }
            const std::string now = code_of_key(state, kit::hit(list, at));
            const std::string code = now.empty() ? pressed_key : now;
            if (code.empty())
                return {};
            if (state.finger_armed && state.finger_key == code)
                return press_picture_key(editor, state, code);
            state.finger_armed = true;
            state.finger_key = code;
            state.focus_code = code;
            state.card_code = code;
            const kit::ControlId key_id = key_control(state, code);
            if (key_id != kit::no_control)
                focus_on(state, key_id);
            return redrawn();
        }
        const bool tap = !state.finger_moved;
        state.finger = false;
        state.finger_moved = false;
        if (!tap)
            return redrawn();
        return tap_at(editor, state, list, state.finger_origin, reach);
    }
    return {};
}

/// Closes a prompt without writing the draft. The focus goes back to where it
/// was when the prompt opened.
///
/// @param[in,out] state the prompt and the focus
void close_prompt(ScreenState& state) {
    focus_on(state, state.prompt_opener);
    state.prompt = Prompt::none;
    state.capture = Capture{};
    state.pending_clash = {};
    state.settling = false;
    state.outcome = 0;
    state.outcomes.clear();
    state.capture_more = false;
    state.finding = Capture{};
    state.exchange_scroll = 0;
}

/// Opens SHARE…. The player's own layout starts under its own name, so its
/// file installs as that layout; any other starts with an empty name.
///
/// @param[in,out] editor the share name
/// @param[in,out] state the prompt
void open_share(Editor& editor, ScreenState& state) {
    open_prompt(state, Prompt::share);
    state.exchange_scroll = 0;
    state.share_field = {};
    state.share_place.clear();
    state.share_copied = false;
    if (editor.layout_is_own()) {
        state.share_field.text = editor.layout_name();
        state.share_field.caret = state.share_field.text.size();
    }
    editor.set_share_name(state.share_field.text);
    focus_on(state, controls::share_name);
}

/// Opens Clone's question, on the name and description it offers, or Rename
/// and Describe's, on the layout's own.
///
/// @param editor the layout in use
/// @param[in,out] state the question
/// @param which Prompt::clone or Prompt::describe
void open_layout_question(const Editor& editor, ScreenState& state, Prompt which) {
    open_prompt(state, which);
    state.exchange_scroll = 0;
    state.layout_name_field = {};
    state.layout_description_field = {};
    if (which == Prompt::clone) {
        state.layout_name_field.text = editor.clone_name();
        state.layout_description_field.text =
            fill(show(editor.text(), words::based_on), {{"layout", editor.layout_name()}});
    } else {
        state.layout_name_field.text = editor.layout_name();
        state.layout_description_field.text = editor.layout_description();
    }
    state.layout_name_field.caret = state.layout_name_field.text.size();
    state.layout_description_field.caret = state.layout_description_field.text.size();
    focus_on(state, controls::layout_name_field);
}

/// Clone or Save in the layout question: makes the clone, or renames and
/// describes the layout in use, then closes the question. A name that cannot
/// be used leaves it open, with the line that says why.
///
/// @param[in,out] editor the layouts
/// @param[in,out] state the question
/// @return what the host is to do
EditorResult answer_layout_question(Editor& editor, ScreenState& state) {
    if (!layout_answer_ready(editor, state))
        return redrawn();
    const std::string name(typed_layout_name(state));
    const std::string description = state.layout_description_field.text;
    const bool made = state.prompt == Prompt::clone ? editor.clone(name, description)
                                                    : editor.describe(name, description);
    if (!made)
        return redrawn();
    if (state.prompt == Prompt::clone) {
        state.list_scroll = 0;
        state.details_scroll = 0;
    }
    close_prompt(state);
    return redrawn();
}

/// The layout question's field that has the focus.
///
/// @param state the question
/// @return the field; null when neither has the focus
kit::TextField* layout_field(ScreenState& state) noexcept {
    if (state.prompt != Prompt::clone && state.prompt != Prompt::describe)
        return nullptr;
    if (state.interaction.focused == controls::layout_name_field)
        return &state.layout_name_field;
    if (state.interaction.focused == controls::layout_description_field)
        return &state.layout_description_field;
    return nullptr;
}

/// Opens IMPORT… before the host has filled the offers.
///
/// @param[in,out] state the prompt
void open_import(ScreenState& state) {
    open_prompt(state, Prompt::import);
    state.exchange_scroll = 0;
    state.importing = {};
    state.import_chosen = -1;
    focus_on(state, controls::import_cancel);
}

/// Moves the focus to OK when it can be pressed, otherwise to CANCEL.
///
/// @param editor the line under the well
/// @param[in,out] state the focus
void focus_finished(const Editor& editor, ScreenState& state) {
    static_cast<void>(editor);
    if (state.prompt == Prompt::find) {
        focus_on(state, controls::find_close);
        return;
    }
    if (state.prompt != Prompt::capture)
        return;
    if (state.capture.state == CaptureState::complete || state.capture.state == CaptureState::clash)
        focus_on(state, controls::capture_ok);
    else
        focus_on(state, controls::capture_cancel);
}

/// Opens the capture for the chosen action, unless its keys cannot be changed.
///
/// @param editor the actions
/// @param[in,out] state the prompt
/// @param replacing the chord being changed; none for + ADD KEY
/// @return true when the capture opened
bool start_capture(const Editor& editor, ScreenState& state, std::optional<std::size_t> replacing) {
    if (editor.details(state.selected).read_only)
        return false;
    open_prompt(state, Prompt::capture);
    state.capture = Capture{};
    state.capture.action = state.selected;
    state.capture.replacing = replacing;
    state.capture.starts = keys::Gesture::press;
    const acts::Action* action = acts::find(state.selected);
    if (action != nullptr && action->by == acts::By::place)
        state.capture.means = acts::By::place;
    else
        state.capture.means = acts::By::letter;
    focus_on(state, controls::capture_cancel);
    return true;
}

/// The control of one keyboard key.
///
/// @param state the shape
/// @param code the W3C code
/// @return the control, or none
kit::ControlId key_control(const ScreenState& state, std::string_view code) {
    const std::span<const kit::KeyPlace> places = kit::keyboard_places(state.shape);
    for (std::size_t index = 0; index < places.size(); ++index) {
        if (places[index].code == code)
            return controls::keyboard_first + static_cast<kit::ControlId>(index);
    }
    return kit::no_control;
}

/// The W3C code of one keyboard control.
///
/// @param state the shape
/// @param id the control
/// @return the code, or empty
std::string code_of_key(const ScreenState& state, kit::ControlId id) {
    if (id < controls::keyboard_first || id >= controls::mouse_first)
        return {};
    const std::span<const kit::KeyPlace> places = kit::keyboard_places(state.shape);
    const auto index = static_cast<std::size_t>(id - controls::keyboard_first);
    if (index >= places.size())
        return {};
    return std::string(places[index].code);
}

/// True when a point lies in the keyboard's well.
///
/// @param list the display list
/// @param at the point
/// @return true when the well holds it
bool in_keyboard_well(const kit::DisplayList& list, kit::Point at) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::keyboard)
            continue;
        const bool clipped = item.clip.width > 0 && item.clip.height > 0;
        return kit::contains(clipped ? item.clip : item.rect, at);
    }
    return false;
}

/// How far the compact keyboard can scroll.
///
/// @param list the display list
/// @return the furthest scroll, in points
int32_t keyboard_scroll_limit(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::keyboard)
            continue;
        const int32_t clip_w = item.clip.width > 0 ? item.clip.width : item.rect.width;
        return std::max(item.rect.width - clip_w, int32_t{0});
    }
    return 0;
}

/// The modifier bits a new chord stores for the layer being shown.
///
/// Ctrl stays Ctrl. On macOS the Cmd layer stores Primary.
///
/// @param layer the layer's bit; 0 is Nothing
/// @param platform the platform
/// @return the bits to store
uint8_t binding_modifiers(uint8_t layer, const keys::Platform& platform) noexcept {
    if (layer == keys::Modifier::meta && platform.primary_is_meta)
        return keys::Modifier::primary;
    return layer;
}

/// The first action a key's card would select.
///
/// While playing wins. A fixed line, such as Escape on the chat line, does not.
///
/// @param editor the card
/// @param code the W3C code
/// @param layer the layer's bit
/// @return the action id, or empty when the key is free
std::string face_action(const Editor& editor, std::string_view code, uint8_t layer) {
    const std::vector<CardLine> lines = key_card(editor, code, layer);
    const std::string playing = show(editor.text(), words::card_while_playing);
    for (const CardLine& line : lines) {
        if (!line.fixed && line.context == playing && !line.id.empty())
            return line.id;
    }
    for (const CardLine& line : lines) {
        if (!line.fixed && !line.id.empty())
            return line.id;
    }
    return {};
}

/// The chord one key of the picture makes in a layer, for an action that
/// reads a letter or a place.
///
/// @param editor the keyboard and the platform
/// @param layer the layer's bit
/// @param code the W3C code
/// @param by whether the action reads the letter or the key's place
/// @return the chord, or nothing for a key no chord can name
std::optional<keys::Chord>
chord_of_key(const Editor& editor, uint8_t layer, std::string_view code, acts::By by) {
    const std::optional<uint16_t> scan = keys::scancode_of(code);
    keys::Chord chord;
    chord.modifiers = binding_modifiers(layer, editor.platform());
    chord.gesture = keys::Gesture::press;
    char32_t printed = 0;
    if (scan)
        printed = editor.keyboard().printed(*scan);
    char32_t upper = printed;
    if (upper >= U'a' && upper <= U'z')
        upper = upper - U'a' + U'A';
    const bool letter = by == acts::By::letter && upper >= U'A' && upper <= U'Z';
    if (letter) {
        chord.kind = keys::TriggerKind::character;
        chord.character = upper;
        if (scan)
            chord.scancode = *scan;
        return chord;
    }
    if (scan) {
        for (const keys::NamedKeySpec& spec : keys::named_keys()) {
            if (spec.scancode != *scan)
                continue;
            chord.kind = keys::TriggerKind::named;
            chord.named = static_cast<uint8_t>(spec.id);
            chord.scancode = spec.scancode;
            return chord;
        }
        chord.kind = keys::TriggerKind::place;
        chord.scancode = *scan;
        return chord;
    }
    return std::nullopt;
}

/// Fills a capture for the action chosen in the list with one key of the
/// picture, and leaves its primary button to bind it.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the prompt
/// @param code the W3C code
/// @return true when the prompt is showing the chord
bool complete_key(Editor& editor, ScreenState& state, std::string_view code) {
    if (keys::position_refused(code) || state.selected.empty())
        return false;
    const acts::Action* action = acts::find(state.selected);
    if (action == nullptr)
        return false;
    std::optional<keys::Chord> chord = chord_of_key(editor, state.layer, code, action->by);
    if (!chord)
        return false;
    if (!start_capture(editor, state, std::nullopt))
        return false;
    state.capture.means =
        chord->kind == keys::TriggerKind::character ? acts::By::letter : acts::By::place;
    state.capture.chord = std::move(chord);
    state.capture.held_modifiers = state.capture.chord->modifiers;
    set_gesture(state.capture, editor, keys::Gesture::press);
    focus_finished(editor, state);
    return true;
}

/// Sets the capture's state from the chord, including a wheel.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the prompt
/// @param chord the mouse button or the wheel
void finish_device(Editor& editor, ScreenState& state, keys::Chord chord) {
    const bool wheel = chord.kind == keys::TriggerKind::wheel;
    state.capture.chord = std::move(chord);
    state.capture.held_modifiers = state.capture.chord->modifiers;
    state.capture.means = acts::By::none;
    state.capture.starts = keys::Gesture::press;
    if (wheel) {
        const CaptureStatus status = capture_status(editor, state.capture);
        if (status.refused)
            state.capture.state = CaptureState::refused;
        else if (status.clash)
            state.capture.state = CaptureState::clash;
        else
            state.capture.state = CaptureState::complete;
    } else {
        set_gesture(state.capture, editor, keys::Gesture::press);
    }
    focus_finished(editor, state);
}

/// The word a mouse control shares with the table.
///
/// @param index the control's place, from 0
/// @return the English word
std::string_view mouse_word(int index) noexcept {
    switch (index) {
    case 0:
        return words::button_left;
    case 1:
        return words::button_right;
    case 2:
        return words::button_middle;
    case 3:
        return words::button_wheel;
    case 4:
        return words::card_back;
    case 5:
        return words::button_forward;
    case 6:
        return words::button_6;
    case 7:
        return words::button_7;
    case 8:
        return words::button_8;
    default:
        return {};
    }
}

/// The chord's button number for one mouse control. The wheel is 0.
///
/// @param index the control's place, from 0
/// @return the button, 1 to 8
uint8_t mouse_button_number(int index) noexcept {
    if (index >= 0 && index <= 2)
        return static_cast<uint8_t>(index + 1);
    if (index >= 4 && index <= 8)
        return static_cast<uint8_t>(index);
    return 0;
}

/// The playing role drawn on one mouse button.
///
/// @param editor the table
/// @param word the button's English word
/// @return the action id, or empty when the button is free
std::string playing_role(const Editor& editor, std::string_view word) {
    if (word.empty())
        return {};
    const std::string shown = show(editor.text(), word);
    for (const RoleLine& row : mouse_table(editor, editor.scheme())) {
        if (row.place_id == "playing" && row.button == shown && !row.action.empty())
            return row.action;
    }
    return {};
}

/// Presses one key of the picture: the inspector shows everything on it.
/// Nothing is changed; the inspector's buttons change a key.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the screen's state
/// @param code the W3C code
/// @return what the host is to do
EditorResult press_picture_key(Editor& editor, ScreenState& state, std::string code) {
    static_cast<void>(editor);
    state.focus_code = code;
    state.card_code = code;
    state.finger_armed = false;
    const kit::ControlId id = key_control(state, code);
    if (id != kit::no_control)
        focus_on(state, id);
    return redrawn();
}

/// The inspector's buttons. Change {action}'s key… opens the capture for the
/// chord the key holds; Use {key} for {action}… fills the capture for the
/// action chosen in the list with this key.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the screen's state
/// @param use true for Use {key} for {action}…
/// @return what the host is to do
EditorResult press_card_button(Editor& editor, ScreenState& state, bool use) {
    const std::string code = state.card_code.empty() ? state.focus_code : state.card_code;
    if (code.empty())
        return {};
    if (use)
        return complete_key(editor, state, code) ? redrawn() : EditorResult{};
    const std::string bound = face_action(editor, code, state.layer);
    if (bound.empty())
        return {};
    state.selected = bound;
    state.details_scroll = 0;
    const acts::Action* action = acts::find(bound);
    const std::optional<keys::Chord> chord =
        chord_of_key(editor, state.layer, code, action != nullptr ? action->by : acts::By::letter);
    const Details details = editor.details(bound);
    std::optional<std::size_t> at;
    for (std::size_t index = 0; chord && index < details.chords.size() && !at; ++index) {
        if (chords_match(details.chords[index].chord, *chord, editor.keyboard(), editor.platform()))
            at = index;
    }
    if (details.read_only || (at && details.chords[*at].fixed))
        return redrawn();
    if (!at && details.chords.size() >= 4)
        return redrawn();
    start_capture(editor, state, at);
    return redrawn();
}

/// Opens the capture for a mouse button, or fills it when the button is free.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the prompt
/// @param index the control's place, from 0
/// @return what the host is to do
EditorResult press_mouse_button(Editor& editor, ScreenState& state, int index) {
    const std::string role = playing_role(editor, mouse_word(index));
    if (!role.empty()) {
        state.selected = role;
        state.details_scroll = 0;
        start_capture(editor, state, std::nullopt);
        return redrawn();
    }
    if (state.selected.empty())
        return {};
    if (!start_capture(editor, state, std::nullopt))
        return {};
    keys::Chord chord;
    chord.gesture = keys::Gesture::press;
    if (index == 3) {
        chord.kind = keys::TriggerKind::wheel;
        chord.wheel = 1;
    } else {
        chord.kind = keys::TriggerKind::mouse;
        chord.button = mouse_button_number(index);
    }
    finish_device(editor, state, std::move(chord));
    return redrawn();
}

/// Opens the capture for one row of the mouse table.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the prompt
/// @param index the row, from 0
/// @return what the host is to do
EditorResult press_mouse_row(Editor& editor, ScreenState& state, int index) {
    const std::vector<RoleLine> rows = mouse_table(editor, editor.scheme());
    if (index < 0 || static_cast<std::size_t>(index) >= rows.size())
        return {};
    const RoleLine& row = rows[static_cast<std::size_t>(index)];
    if (!row.free && !row.action.empty()) {
        state.selected = row.action;
        state.details_scroll = 0;
    } else if (state.selected.empty()) {
        return {};
    }
    start_capture(editor, state, std::nullopt);
    return redrawn();
}

/// The control of one layer pill.
///
/// @param layer the layer's bit
/// @return the control
kit::ControlId layer_control(uint8_t layer) noexcept {
    if (layer == keys::Modifier::shift)
        return controls::layer_shift;
    if (layer == keys::Modifier::ctrl)
        return controls::layer_ctrl;
    if (layer == keys::Modifier::alt)
        return controls::layer_alt;
    if (layer == keys::Modifier::meta)
        return controls::layer_cmd;
    return controls::layer_none;
}

/// The layer Left or Right reaches from the one showing.
///
/// @param layer the layer's bit
/// @param forward true for Right
/// @param command true when the Cmd layer is shown
/// @return the next layer's bit
uint8_t next_layer(uint8_t layer, bool forward, bool command) noexcept {
    const uint8_t bits[] = {
        0,
        keys::Modifier::shift,
        keys::Modifier::ctrl,
        keys::Modifier::alt,
        keys::Modifier::meta,
    };
    const int count = command ? 5 : 4;
    int index = 0;
    for (int place = 0; place < count; ++place) {
        if (bits[place] == layer)
            index = place;
    }
    if (forward)
        index = (index + 1) % count;
    else
        index = (index + count - 1) % count;
    return bits[index];
}

/// The filter pills' controls, in the order they show.
constexpr kit::ControlId filter_controls[] = {
    controls::filter_all,
    controls::filter_changed,
    controls::filter_clashes,
    controls::filter_unbound,
    controls::filter_latchable,
};

/// The filters, in the pills' order.
constexpr Filter filter_order[] = {
    Filter::all, Filter::changed, Filter::clashes, Filter::unbound, Filter::latchable
};

/// A filter pill's place among the pills.
///
/// @param id the control
/// @return its place from 0, or -1 when it is not a pill
int filter_place(kit::ControlId id) noexcept {
    for (int place = 0; place < 5; ++place) {
        if (filter_controls[place] == id)
            return place;
    }
    return -1;
}

/// Chooses the category above or below the one in use in the nav, skipping
/// its headings, and keeps the focus on it. The nav is one Tab stop, so the
/// arrows move within it; at an end the category stays.
///
/// @param editor the categories
/// @param[in,out] state the category, the scroll and the focus
/// @param list the display list, for how far the nav is scrolled
/// @param down true for Down
/// @return what the host is to do
EditorResult
step_category(const Editor& editor, ScreenState& state, const kit::DisplayList& list, bool down) {
    const std::vector<CategoryEntry> categories = editor.categories();
    const auto count = static_cast<int>(categories.size());
    int at = -1;
    for (int place = 0; place < count; ++place) {
        if (categories[static_cast<std::size_t>(place)].id == state.category)
            at = place;
    }
    const int step = down ? 1 : -1;
    for (int place = at + step; place >= 0 && place < count; place += step) {
        const CategoryEntry& entry = categories[static_cast<std::size_t>(place)];
        const kit::ControlId id = controls::nav_first + static_cast<kit::ControlId>(place);
        if (entry.id.rfind("heading.", 0) == 0)
            continue;
        // The nav scrolls no further than shows the entry whole.
        if (const std::optional<kit::ScrollArea> nav = pane_area(editor, state, list, Pane::nav)) {
            const int32_t top = place * large_nav_row_height;
            const int32_t end = top + large_nav_row_height - nav->view.height;
            state.nav_scroll = std::clamp(nav->offset, std::max(end, int32_t{0}), top);
        }
        state.category = entry.id;
        state.list_scroll = 0;
        focus_on(state, id);
        return redrawn();
    }
    return {};
}

/// Chooses the filter left or right of the one in use, round from the last
/// to the first, and keeps the focus on its pill. The pills are one Tab
/// stop, so the arrows move within them.
///
/// @param[in,out] state the filter, the scroll and the focus
/// @param list the display list, for the pills it shows
/// @param right true for Right
/// @return what the host is to do
EditorResult step_filter(ScreenState& state, const kit::DisplayList& list, bool right) {
    int at = 0;
    for (int place = 0; place < 5; ++place) {
        if (filter_order[place] == state.filter)
            at = place;
    }
    for (int tried = 1; tried < 5; ++tried) {
        const int place = (at + (right ? tried : 5 - tried)) % 5;
        if (kit::control_of(list, filter_controls[place]) == nullptr)
            continue;
        state.filter = filter_order[place];
        state.list_scroll = 0;
        focus_on(state, filter_controls[place]);
        return redrawn();
    }
    return {};
}

/// Shows one picture and puts the focus where that picture's keys start.
///
/// @param[in,out] editor the scheme, for the mouse
/// @param[in,out] state the picture
/// @param shown which picture
void show_view(Editor& editor, ScreenState& state, View shown) {
    state.view = shown;
    state.details_page = false;
    state.menu = Menu::none;
    state.card_code.clear();
    if (shown == View::mouse) {
        const bool left = editor.scheme() == keys::PointerScheme::left_click;
        focus_on(state, left ? controls::scheme_left : controls::scheme_right);
        return;
    }
    if (shown != View::keyboard) {
        focus_on(state, controls::view_list);
        return;
    }
    if (state.focus_code.empty()) {
        const std::span<const kit::KeyPlace> places = kit::keyboard_places(state.shape);
        if (!places.empty())
            state.focus_code = std::string(places.front().code);
    }
    const kit::ControlId id = key_control(state, state.focus_code);
    if (id != kit::no_control)
        focus_on(state, id);
    else
        focus_on(state, controls::view_keyboard);
}

/// Moves the focus to the nearest key in one direction, and scrolls it into the well.
///
/// @param[in,out] state the focus and the scroll
/// @param list the display list
/// @param pressed the arrow
/// @return what the host is to do
EditorResult move_key(ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    const std::span<const kit::KeyPlace> places = kit::keyboard_places(state.shape);
    if (places.empty())
        return {};
    std::size_t from = 0;
    bool found = false;
    for (std::size_t index = 0; index < places.size(); ++index) {
        if (places[index].code == state.focus_code) {
            from = index;
            found = true;
        }
    }
    if (!found) {
        const std::string code = code_of_key(state, state.interaction.focused);
        for (std::size_t index = 0; index < places.size(); ++index) {
            if (places[index].code == code) {
                from = index;
                found = true;
            }
        }
    }
    if (!found)
        return {};
    const int32_t from_x =
        static_cast<int32_t>(places[from].x) + static_cast<int32_t>(places[from].w) / 2;
    const int32_t from_y =
        static_cast<int32_t>(places[from].y) + static_cast<int32_t>(places[from].h) / 2;
    const int32_t x_sign = pressed == kit::Key::right ? 1 : pressed == kit::Key::left ? -1 : 0;
    const int32_t y_sign = pressed == kit::Key::down ? 1 : pressed == kit::Key::up ? -1 : 0;
    std::size_t best = from;
    bool any = false;
    int64_t best_score = 0;
    for (std::size_t index = 0; index < places.size(); ++index) {
        if (index == from)
            continue;
        const int32_t at_x =
            static_cast<int32_t>(places[index].x) + static_cast<int32_t>(places[index].w) / 2;
        const int32_t at_y =
            static_cast<int32_t>(places[index].y) + static_cast<int32_t>(places[index].h) / 2;
        const int32_t dx = at_x - from_x;
        const int32_t dy = at_y - from_y;
        const int32_t primary = x_sign != 0 ? dx * x_sign : dy * y_sign;
        int32_t off = x_sign != 0 ? dy : dx;
        if (off < 0)
            off = -off;
        if (primary <= 0 || off > primary * 2 + 4)
            continue;
        const int64_t score =
            static_cast<int64_t>(primary) * primary + static_cast<int64_t>(off) * off * 4;
        if (!any || score < best_score) {
            best = index;
            best_score = score;
            any = true;
        }
    }
    if (!any)
        return {};
    const std::string code(places[best].code);
    const kit::ControlId id = controls::keyboard_first + static_cast<kit::ControlId>(best);
    const kit::Control* key = kit::control_of(list, id);
    if (key != nullptr) {
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::keyboard)
                continue;
            const bool clipped = item.clip.width > 0 && item.clip.height > 0;
            const kit::Rect& clip = clipped ? item.clip : item.rect;
            int32_t scroll = state.keyboard_scroll;
            if (key->rect.x < clip.x)
                scroll -= clip.x - key->rect.x;
            else if (key->rect.x + key->rect.width > clip.x + clip.width)
                scroll += key->rect.x + key->rect.width - (clip.x + clip.width);
            if (scroll < 0)
                scroll = 0;
            const int32_t limit = keyboard_scroll_limit(list);
            if (scroll > limit)
                scroll = limit;
            state.keyboard_scroll = scroll;
        }
    }
    state.focus_code = code;
    state.card_code.clear();
    focus_on(state, id);
    return redrawn();
}

/// Outlines the chosen action on the keyboard.
///
/// @param editor the action's keys
/// @param[in,out] state the picture
void find_on_keyboard(const Editor& editor, ScreenState& state) {
    state.outline = state.selected;
    state.view = View::keyboard;
    state.details_page = false;
    state.menu = Menu::none;
    state.card_code.clear();
    const std::vector<std::string> codes = keys_of(editor, state.selected);
    if (!codes.empty())
        state.focus_code = codes.front();
    const kit::ControlId id = key_control(state, state.focus_code);
    if (id != kit::no_control)
        focus_on(state, id);
    else
        focus_on(state, controls::view_keyboard);
}

/// Writes a finished capture and closes the prompt. From the details, the
/// focus goes to the chord just given; from the inspector's buttons, which
/// change with the draft, to the key they were for.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the prompt and the chosen row
/// @param choice replace or swap
/// @return what the host is to do
EditorResult finish_apply(Editor& editor, ScreenState& state, ClashChoice choice) {
    const ApplyResult applied = apply_capture(editor, state.capture, choice);
    if (!applied.applied)
        return {};
    if (!applied.select.empty())
        state.selected = applied.select;
    state.details_scroll = 0;
    state.list_scroll = 0;
    // A changed chord keeps its place, and a new one is the last.
    std::optional<std::size_t> given = state.capture.replacing;
    const std::size_t held = editor.details(state.selected).chords.size();
    if (!given && held > 0)
        given = held - 1;
    close_prompt(state);
    if (state.details_page || detail_control(state.interaction.focused))
        focus_chord(state, given);
    const kit::ControlId opener = state.interaction.focused;
    if (opener == controls::card_change || opener == controls::card_use) {
        const std::string& code = state.card_code.empty() ? state.focus_code : state.card_code;
        focus_on(state, key_control(state, code));
    }
    return redrawn();
}

/// The capture's primary button: a free chord is bound, a chord in use opens
/// the clash question with its first outcome marked and nothing changed.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the prompt
/// @return what the host is to do
EditorResult press_ok(Editor& editor, ScreenState& state) {
    const CaptureStatus status = capture_status(editor, state.capture);
    if (!status.ok_enabled)
        return {};
    if (state.capture.state == CaptureState::clash && status.clash) {
        state.pending_clash = *status.clash;
        if (state.pending_clash.a != state.capture.action &&
            state.pending_clash.b == state.capture.action)
            std::swap(state.pending_clash.a, state.pending_clash.b);
        open_prompt(state, Prompt::clash);
        state.settling = false;
        state.outcome = 0;
        state.outcomes = clash_outcomes(editor, state);
        focus_on(state, controls::clash_another);
        return redrawn();
    }
    if (state.capture.state != CaptureState::complete)
        return {};
    return finish_apply(editor, state, ClashChoice::replace);
}

/// The clash question's confirm button: applies the marked outcome.
///
/// @param[in,out] editor the draft
/// @param[in,out] state the question
/// @return what the host is to do
EditorResult confirm_clash(Editor& editor, ScreenState& state) {
    if (state.prompt != Prompt::clash)
        return {};
    if (state.settling) {
        const keys::Clash clash = state.pending_clash;
        if (!settle(editor, clash, state.outcome == 0 ? Settle::keep_here : Settle::keep_there))
            return {};
        state.selected = clash.a;
        state.details_scroll = 0;
        close_prompt(state);
        // Settle… goes with the clash.
        focus_chord(state, index_of_chord(editor, state.selected, clash.chord));
        return redrawn();
    }
    const bool swap = state.outcome == 1 && state.capture.replacing.has_value();
    return finish_apply(editor, state, swap ? ClashChoice::swap : ClashChoice::replace);
}

/// Settle… on a draft clash: the clash question, its first outcome marked.
///
/// @param editor the draft clash
/// @param[in,out] state the question
/// @return what the host is to do
EditorResult open_settle(Editor& editor, ScreenState& state) {
    const std::optional<keys::Clash> clash = editor.draft_clash(state.selected);
    if (!clash)
        return {};
    open_prompt(state, Prompt::clash);
    state.pending_clash = *clash;
    state.settling = true;
    state.outcome = 0;
    state.outcomes = clash_outcomes(editor, state);
    focus_on(
        state,
        index_of_chord(editor, clash->a, clash->chord) ? controls::clash_another
                                                       : controls::clash_cancel
    );
    return redrawn();
}

/// Opens Find by key, listening for a chord.
///
/// @param[in,out] state the prompt
void start_finding(ScreenState& state) {
    open_prompt(state, Prompt::find);
    state.finding = Capture{};
    focus_on(state, controls::find_close);
}

/// A Find by key row's Open ›: chooses that action in the list and closes.
/// The list shows All actions when the open category lacks it, or Menu
/// buttons for one of those, which All actions leaves out.
///
/// @param editor the rows
/// @param[in,out] state the list
/// @param index the row's place, from 0
/// @return what the host is to do
EditorResult choose_found(Editor& editor, ScreenState& state, std::size_t index) {
    if (state.prompt != Prompt::find || !state.finding.chord)
        return {};
    const std::vector<ChordUse> uses = find_by_chord(editor, *state.finding.chord);
    if (index >= uses.size())
        return {};
    const std::string id = uses[index].id;
    close_prompt(state);
    state.view = View::list;
    state.details_page = false;
    state.selected = id;
    state.details_scroll = 0;
    bool listed = false;
    for (const Row& row : editor.rows(state.category, state.filter, state.search.text)) {
        if (row.id == id)
            listed = true;
    }
    if (!listed) {
        state.category = id.starts_with("gui.") ? "mod.menus" : "all";
        state.filter = Filter::all;
        state.search = {};
    }
    state.list_scroll = 0;
    focus_on(state, controls::list);
    return redrawn();
}

/// The chord's button number for a platform button. SDL's right and middle
/// are the other way round from the numbers a chord stores.
///
/// @param button the platform button
/// @return the chord's button
uint8_t stored_button(uint8_t button) noexcept {
    if (button == 3)
        return 2;
    if (button == 2)
        return 3;
    return button;
}

/// A pointer while a prompt covers the list.
///
/// A button in the well finishes the chord, or starts it again once a chord
/// is showing. OK and CANCEL take the primary button only.
///
/// @param[in,out] editor the model
/// @param[in,out] state the prompt
/// @param list the display list
/// @param kind a move, a press or a release
/// @param button the platform button
/// @param at the pointer
/// @return what the host is to do
EditorResult prompt_pointer(
    Editor& editor,
    ScreenState& state,
    const kit::DisplayList& list,
    PointerKind kind,
    uint8_t button,
    kit::Point at
) {
    if (kind == PointerKind::move) {
        const kit::PointerOutcome moved = kit::pointer_move(state.interaction, list, at);
        if (moved.result == kit::PointerResult::redraw)
            return redrawn();
        return {};
    }
    const kit::Control* well = kit::control_of(list, controls::capture_well);
    const bool in_well = well != nullptr && kit::contains(well->rect, at);
    const kit::Control* find_well = kit::control_of(list, controls::find_well);
    const bool in_find_well = find_well != nullptr && kit::contains(find_well->rect, at);
    if (kind == PointerKind::down && state.prompt == Prompt::find && in_find_well && button >= 1 &&
        button <= 8) {
        // A button in the well is the chord looked up, or listens again once
        // one is showing.
        if (!state.finding.chord) {
            keys::InputEvent event;
            event.kind = keys::InputKind::button;
            event.down = true;
            event.button = stored_button(button);
            capture_button(state.finding, editor, event);
            return redrawn();
        }
        state.finding = Capture{};
        return redrawn();
    }
    if (kind == PointerKind::down) {
        if (state.prompt == Prompt::capture && in_well && button >= 1 && button <= 8) {
            if (state.capture.state == CaptureState::waiting) {
                keys::InputEvent event;
                event.kind = keys::InputKind::button;
                event.down = true;
                event.button = stored_button(button);
                capture_button(state.capture, editor, event);
                focus_finished(editor, state);
                return redrawn();
            }
            state.capture.chord.reset();
            state.capture.state = CaptureState::waiting;
            state.capture.escape_down_ms = 0;
            state.capture.held_modifiers = 0;
            focus_on(state, controls::capture_cancel);
            return redrawn();
        }
        if (button != 1)
            return {};
        const kit::PointerOutcome pressed = kit::pointer_down(state.interaction, list, at);
        if (pressed.result == kit::PointerResult::redraw)
            return redrawn();
        return {};
    }
    if (button != 1)
        return {};
    const kit::PointerOutcome released = kit::pointer_up(state.interaction, list, at);
    if (released.result != kit::PointerResult::activated)
        return released.result == kit::PointerResult::redraw ? redrawn() : EditorResult{};
    return activate(editor, state, list, released.control);
}

} // namespace

std::optional<kit::Rect>
focused_field(const ScreenState& state, const kit::DisplayList& list) noexcept {
    if (state.prompt == Prompt::share && state.interaction.focused == controls::share_name) {
        const kit::Control* field = kit::control_of(list, controls::share_name);
        if (field == nullptr)
            return std::nullopt;
        return field->rect;
    }
    if ((state.prompt == Prompt::clone || state.prompt == Prompt::describe) &&
        (state.interaction.focused == controls::layout_name_field ||
         state.interaction.focused == controls::layout_description_field)) {
        const kit::Control* field = kit::control_of(list, state.interaction.focused);
        if (field == nullptr)
            return std::nullopt;
        return field->rect;
    }
    if (state.prompt != Prompt::none)
        return std::nullopt;
    if (state.interaction.focused != controls::search)
        return std::nullopt;
    const kit::Control* field = kit::control_of(list, controls::search);
    if (field == nullptr)
        return std::nullopt;
    return field->rect;
}

EditorResult editor_pointer(
    Editor& editor,
    ScreenState& state,
    const kit::DisplayList& list,
    PointerKind kind,
    uint8_t button,
    kit::Point at,
    int32_t finger_reach,
    uint8_t clicks
) {
    if (kind == PointerKind::down) {
        // The second press of a double click on a row was aimed at the row,
        // not at what the page it opened has under the pointer.
        const bool repeated = state.page_pressed && clicks >= 2;
        state.page_pressed = false;
        if (repeated)
            return {};
    }
    if (state.prompt != Prompt::none)
        return prompt_pointer(editor, state, list, kind, button, at);
    if (state.bar != ScreenState::Bar::none) {
        if (kind == PointerKind::move) {
            if (move_bar(state, editor, list, at))
                return redrawn();
            return {};
        }
        if (kind == PointerKind::up) {
            state.bar = ScreenState::Bar::none;
            return redrawn();
        }
    }
    if (finger_reach > 0 || state.finger)
        return finger_pointer(editor, state, list, kind, button, at, finger_reach);

    if (kind == PointerKind::move) {
        bool card_changed = false;
        if (state.view == View::keyboard) {
            const std::string code = code_of_key(state, kit::hit(list, at));
            if (code != state.card_code) {
                state.card_code = code;
                card_changed = true;
            }
        }
        const kit::PointerOutcome moved = kit::pointer_move(state.interaction, list, at);
        if (state.menu != Menu::none) {
            const kit::ControlId under = kit::hit(list, at);
            if (menu_item(under)) {
                const int32_t marked = under - controls::menu_first;
                if (marked != state.menu_marked) {
                    state.menu_marked = marked;
                    return redrawn();
                }
            }
        }
        if (moved.result == kit::PointerResult::redraw || card_changed)
            return redrawn();
        return {};
    }
    if (kind == PointerKind::down)
        return button == 1 ? press_at(editor, state, list, at) : EditorResult{};
    return release_at(editor, state, list, at);
}

EditorResult
editor_key(Editor& editor, ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    if (state.prompt != Prompt::none) {
        const bool question = state.confirmation();
        if (pressed == kit::Key::escape && !question) {
            close_prompt(state);
            return redrawn();
        }
        if (state.prompt == Prompt::share && state.interaction.focused == controls::share_name &&
            (pressed == kit::Key::left || pressed == kit::Key::right || pressed == kit::Key::home ||
             pressed == kit::Key::end || pressed == kit::Key::backspace ||
             pressed == kit::Key::delete_forward)) {
            if (kit::edit_text(state.share_field, pressed)) {
                editor.set_share_name(state.share_field.text);
                return redrawn();
            }
            return {};
        }
        if (kit::TextField* field = layout_field(state)) {
            if (pressed == kit::Key::enter)
                return answer_layout_question(editor, state);
            if (pressed == kit::Key::left || pressed == kit::Key::right ||
                pressed == kit::Key::home || pressed == kit::Key::end ||
                pressed == kit::Key::backspace || pressed == kit::Key::delete_forward) {
                if (kit::edit_text(*field, pressed))
                    return redrawn();
                return {};
            }
        }
        // Both axes follow Tab through the answers and any outcome cards.
        const auto outcome = question ? kit::question_control_key(state.interaction, list, pressed)
                                      : kit::key(state.interaction, list, pressed);
        if (outcome.result == kit::KeyResult::redraw)
            return redrawn();
        if (outcome.result == kit::KeyResult::to_control)
            return activate(editor, state, list, outcome.control);
        return {};
    }
    if (state.menu != Menu::none)
        return menu_key(editor, state, list, pressed);
    if (pressed == kit::Key::escape)
        return escape_key(editor, state);
    // The list's own keys return before kit::key. Show the ring again on the
    // control a click or a key placed; an opening focus is left as it is.
    if (pressed != kit::Key::yes && pressed != kit::Key::no && pressed != kit::Key::info)
        kit::show_ring_for_key(state.interaction);

    // The first stop takes the keys from the first key, with the ring hidden,
    // unless the host already opened the screen (and may have asked for the ring).
    // While that opening focus has not been moved, the aimed control is none,
    // so a key does what it did when nothing was focused, and Tab still moves
    // on from the real focus. A pointer move hides the ring and leaves the
    // aimed control, so the keys still act on the row a click chose.
    kit::focus_opened(state.interaction, list, false);
    const kit::ControlId aimed =
        state.interaction.focus_shown ? state.interaction.focused : kit::no_control;
    // A pointer opened Compact's details page and left the keys on the list
    // under it: the first key takes them to the page.
    if (state.details_page && aimed == controls::list) {
        focus_on(state, controls::back);
        return redrawn();
    }
    // One of the details' controls can go while it has the focus, as a chord's
    // do when it is taken off: the keys go on from + Add a key. One the wheel
    // took out of view is shown again before a key acts on it.
    if (detail_control(aimed)) {
        const kit::Control* control = kit::control_of(list, aimed);
        const bool acts = pressed == kit::Key::enter || pressed == kit::Key::space ||
                          pressed == kit::Key::delete_forward;
        if (control == nullptr) {
            const bool add = kit::control_of(list, controls::detail_add) != nullptr;
            focus_on(state, add ? controls::detail_add : first_detail(list));
            return redrawn();
        }
        if (acts && !controls::in_view(*control)) {
            state.reveal_focus = true;
            return redrawn();
        }
    }
    const bool on_search = aimed == controls::search;
    if (on_search && (pressed == kit::Key::left || pressed == kit::Key::right ||
                      pressed == kit::Key::home || pressed == kit::Key::end ||
                      pressed == kit::Key::backspace || pressed == kit::Key::delete_forward)) {
        if (kit::edit_text(state.search, pressed)) {
            state.list_scroll = 0;
            return redrawn();
        }
        return {};
    }
    if (pressed == kit::Key::delete_forward && chord_row(aimed)) {
        editor.remove_chord(
            state.selected, static_cast<std::size_t>(aimed - controls::chord_row_first)
        );
        return redrawn();
    }
    if (pressed == kit::Key::delete_forward && chord_remove(aimed)) {
        editor.remove_chord(
            state.selected, static_cast<std::size_t>(aimed - controls::chord_first)
        );
        return redrawn();
    }

    const kit::ControlId focused = aimed;
    const bool on_view = focused == controls::view_list || focused == controls::view_keyboard ||
                         focused == controls::view_mouse;
    const bool on_layer = focused == controls::layer_none || focused == controls::layer_shift ||
                          focused == controls::layer_ctrl || focused == controls::layer_alt ||
                          focused == controls::layer_cmd;
    const bool on_scheme = focused == controls::scheme_right || focused == controls::scheme_left;
    const bool on_nav = focused >= controls::nav_first && focused < controls::row_first;
    const bool on_pill = filter_place(focused) >= 0;
    const bool on_key = focused >= controls::keyboard_first && focused < controls::mouse_first;
    if (on_nav && (pressed == kit::Key::up || pressed == kit::Key::down))
        return step_category(editor, state, list, pressed == kit::Key::down);
    if (on_pill && (pressed == kit::Key::left || pressed == kit::Key::right))
        return step_filter(state, list, pressed == kit::Key::right);
    if (on_view && (pressed == kit::Key::left || pressed == kit::Key::right)) {
        return editor_command(
            editor,
            state,
            list,
            pressed == kit::Key::right ? EditorCommand::next_view : EditorCommand::previous_view
        );
    }
    if (on_layer && (pressed == kit::Key::left || pressed == kit::Key::right)) {
        const uint8_t layer =
            next_layer(state.layer, pressed == kit::Key::right, editor.platform().primary_is_meta);
        state.layer = layer;
        focus_on(state, layer_control(layer));
        return redrawn();
    }
    if (on_scheme && (pressed == kit::Key::left || pressed == kit::Key::right)) {
        if (editor.scheme() == keys::PointerScheme::left_click) {
            editor.set_scheme(keys::PointerScheme::right_click);
            focus_on(state, controls::scheme_right);
        } else {
            editor.set_scheme(keys::PointerScheme::left_click);
            focus_on(state, controls::scheme_left);
        }
        return redrawn();
    }
    if (on_key && (pressed == kit::Key::left || pressed == kit::Key::right ||
                   pressed == kit::Key::up || pressed == kit::Key::down))
        return move_key(state, list, pressed);
    if (on_key && (pressed == kit::Key::enter || pressed == kit::Key::space)) {
        const std::string code = code_of_key(state, focused);
        if (!code.empty()) {
            // Return presses the key and hides the ring. Space keeps it.
            if (pressed == kit::Key::enter)
                state.interaction.focus_shown = false;
            return press_picture_key(editor, state, code);
        }
    }

    // The mouse table and the list of keys are read, not chosen from: the
    // keys that move a list scroll them.
    if (aimed == controls::mouse_table || aimed == controls::key_list) {
        const Pane pane = aimed == controls::mouse_table ? Pane::mouse : Pane::keys;
        const std::optional<kit::ScrollArea> area = pane_area(editor, state, list, pane);
        const int32_t row = pane == Pane::mouse ? list_row_height(size_of(list))
                                                : kit::metrics_of(size_of(list)).small_line * 3;
        std::optional<int32_t> moved;
        if (pressed == kit::Key::up || pressed == kit::Key::down)
            moved = pressed == kit::Key::up ? -row : row;
        else if (area && (pressed == kit::Key::page_up || pressed == kit::Key::page_down))
            moved = pressed == kit::Key::page_up ? -area->view.height : area->view.height;
        else if (area && (pressed == kit::Key::home || pressed == kit::Key::end))
            moved = pressed == kit::Key::home ? -area->limit : area->limit;
        if (moved) {
            if (!area)
                return {};
            scroll_of(state, pane) = std::clamp(area->offset + *moved, int32_t{0}, area->limit);
            return redrawn();
        }
    }

    const bool on_list = aimed == controls::list;
    if (on_list &&
        (pressed == kit::Key::up || pressed == kit::Key::down || pressed == kit::Key::page_up ||
         pressed == kit::Key::page_down || pressed == kit::Key::home || pressed == kit::Key::end)) {
        const int32_t page = rows_shown(editor, state, list);
        int32_t step = 0;
        bool home = false;
        bool end = false;
        if (pressed == kit::Key::up)
            step = -1;
        else if (pressed == kit::Key::down)
            step = 1;
        else if (pressed == kit::Key::page_up)
            step = -page;
        else if (pressed == kit::Key::page_down)
            step = page;
        else if (pressed == kit::Key::home)
            home = true;
        else
            end = true;
        move_row(state, editor, list, step, home, end);
        return redrawn();
    }
    if (on_list && (pressed == kit::Key::enter || pressed == kit::Key::space))
        return open_details(state, list);

    if (pressed == kit::Key::left && left_to_list(list, aimed)) {
        focus_on(state, controls::list);
        return redrawn();
    }

    const kit::KeyOutcome outcome = kit::key(state.interaction, list, pressed);
    if (outcome.result == kit::KeyResult::redraw) {
        state.reveal_focus = true;
        return redrawn();
    }
    if (outcome.result == kit::KeyResult::to_control) {
        if (outcome.control == controls::search) {
            if (kit::edit_text(state.search, pressed)) {
                state.list_scroll = 0;
                return redrawn();
            }
            return {};
        }
        if (outcome.control == controls::list)
            return open_details(state, list);
        return activate(editor, state, list, outcome.control);
    }
    if (outcome.result == kit::KeyResult::scroll) {
        const bool details = details_focused(state);
        const int32_t page = rows_shown(editor, state, list);
        const int32_t step =
            pressed == kit::Key::page_up || pressed == kit::Key::home ? -page : page;
        if (pressed == kit::Key::home || pressed == kit::Key::end) {
            if (details) {
                const std::optional<kit::ScrollArea> area =
                    pane_area(editor, state, list, Pane::details);
                state.details_scroll = pressed == kit::Key::home || !area ? 0 : area->limit;
            } else {
                const std::optional<kit::ScrollArea> area = list_area(editor, state, list);
                state.list_scroll = pressed == kit::Key::home || !area ? 0 : area->limit;
            }
            return redrawn();
        }
        return turn_pane(
            state,
            editor,
            list,
            details ? Pane::details : Pane::list,
            pressed == kit::Key::page_up ? static_cast<float>(-step) : static_cast<float>(step)
        );
    }
    if (outcome.result == kit::KeyResult::cancel)
        return leave(editor, state);
    return {};
}

EditorResult editor_text(
    Editor& editor, ScreenState& state, const kit::DisplayList& list, std::string_view utf8
) {
    static_cast<void>(list);
    if (kit::TextField* field = layout_field(state)) {
        if (!kit::insert_text(*field, utf8))
            return {};
        return redrawn();
    }
    if (state.prompt == Prompt::share && state.interaction.focused == controls::share_name) {
        if (!kit::insert_text(state.share_field, utf8))
            return {};
        editor.set_share_name(state.share_field.text);
        return redrawn();
    }
    if (state.prompt != Prompt::none)
        return {};
    // Typed text reaches the search whenever it holds the focus. The editor
    // opens on the List tab, so an opening focus never lands on the search.
    // Return hides the ring and the next character is still taken.
    if (state.interaction.focused != controls::search)
        return {};
    if (!kit::insert_text(state.search, utf8))
        return {};
    state.list_scroll = 0;
    return redrawn();
}

EditorResult editor_wheel(
    Editor& editor,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point at,
    float notches,
    uint8_t modifiers
) {
    if (state.prompt != Prompt::none) {
        if (state.prompt == Prompt::share || state.prompt == Prompt::paste ||
            state.prompt == Prompt::import) {
            const kit::Control* bar = kit::control_of(list, controls::exchange_bar);
            kit::ControlId block_id = controls::share_text;
            if (state.prompt == Prompt::paste)
                block_id = controls::paste_list;
            else if (state.prompt == Prompt::import)
                block_id = controls::import_list;
            const kit::Control* block = kit::control_of(list, block_id);
            const bool over_block = block != nullptr && kit::contains(block->rect, at);
            const bool over_bar = bar != nullptr && kit::contains(bar->rect, at);
            if (bar != nullptr && block != nullptr && (over_block || over_bar)) {
                const int32_t limit = std::max(bar->group - block->rect.height, int32_t{0});
                const int32_t step =
                    std::max(kit::metrics_of(size_of(list)).small_line, int32_t{1});
                const int32_t delta = notches > 0.0F ? -step : step;
                const int32_t next = std::clamp(state.exchange_scroll + delta, int32_t{0}, limit);
                if (next != state.exchange_scroll) {
                    state.exchange_scroll = next;
                    return redrawn();
                }
            }
        }
        const kit::Control* well = kit::control_of(list, controls::capture_well);
        if (state.prompt == Prompt::capture && state.capture.state == CaptureState::waiting &&
            well != nullptr && kit::contains(well->rect, at)) {
            keys::InputEvent event;
            event.kind = keys::InputKind::wheel;
            if (notches > 0)
                event.wheel_y = 1;
            else if (notches < 0)
                event.wheel_y = -1;
            event.modifiers = modifiers;
            capture_wheel(state.capture, editor, event);
            focus_finished(editor, state);
            return redrawn();
        }
        return {};
    }
    if (state.menu != Menu::none)
        return turn_pane(state, editor, list, Pane::menu, notches);
    if (state.view == View::keyboard && in_keyboard_well(list, at)) {
        const int32_t step = 24;
        const int32_t delta = notches > 0 ? -step : step;
        const int32_t next =
            std::clamp(state.keyboard_scroll + delta, int32_t{0}, keyboard_scroll_limit(list));
        if (next == state.keyboard_scroll)
            return {};
        state.keyboard_scroll = next;
        return redrawn();
    }
    const Pane pane = pane_at(list, at);
    if (pane == Pane::none)
        return {};
    return turn_pane(state, editor, list, pane, notches);
}

EditorResult editor_command(
    Editor& editor, ScreenState& state, const kit::DisplayList& list, EditorCommand command
) {
    if (state.prompt != Prompt::none) {
        if (command == EditorCommand::back) {
            close_prompt(state);
            return redrawn();
        }
        // Menu on the close question is its Save.
        if (command == EditorCommand::save && state.prompt == Prompt::leave)
            return activate(editor, state, list, controls::leave_save);
        return {};
    }
    if (command == EditorCommand::next_view || command == EditorCommand::previous_view) {
        const bool next = command == EditorCommand::next_view;
        const View view = state.view == View::list       ? (next ? View::keyboard : View::mouse)
                          : state.view == View::keyboard ? (next ? View::mouse : View::list)
                                                         : (next ? View::list : View::keyboard);
        show_view(editor, state, view);
        focus_on(
            state,
            view == View::list       ? controls::view_list
            : view == View::keyboard ? controls::view_keyboard
                                     : controls::view_mouse
        );
        return redrawn();
    }
    if (command == EditorCommand::add_key) {
        if (state.selected.empty())
            return {};
        const Details action = editor.details(state.selected);
        if (action.read_only || action.chords.size() >= 4)
            return {};
        start_capture(editor, state, std::nullopt);
        return redrawn();
    }
    if (command == EditorCommand::find) {
        focus_on(state, controls::search);
        return redrawn();
    }
    if (command == EditorCommand::back) {
        if (state.details_page)
            return leave_page(state);
        return leave(editor, state);
    }
    if (command == EditorCommand::save) {
        if (!editor.can_save())
            return {};
        return asked(EditorAction::save, {}, false);
    }
    if (command == EditorCommand::undo) {
        if (!editor.undo())
            return {};
        state.details_scroll = 0;
        return redrawn();
    }
    return {};
}

EditorResult
editor_stick(Editor& editor, ScreenState& state, const kit::DisplayList& list, float notches) {
    if (state.prompt != Prompt::none)
        return {};
    Pane pane = details_focused(state) ? Pane::details : Pane::list;
    if (state.view == View::mouse)
        pane = Pane::mouse;
    else if (state.view == View::keyboard)
        pane = Pane::keys;
    return turn_pane(state, editor, list, pane, notches);
}

EditorResult
editor_capture_input(Editor& editor, ScreenState& state, const keys::InputEvent& event) {
    if (state.prompt == Prompt::find) {
        // Find by key listens as the capture does, for an action of its own.
        // A finished chord is listed; a tap of Escape closes.
        if (state.finding.chord)
            return {};
        if (event.kind == keys::InputKind::key) {
            const CaptureEvent happened = capture_key(state.finding, editor, event);
            if (happened == CaptureEvent::cancelled) {
                close_prompt(state);
                return redrawn();
            }
            return happened == CaptureEvent::changed ? redrawn() : EditorResult{};
        }
        if (event.kind == keys::InputKind::button)
            capture_button(state.finding, editor, event);
        else if (event.kind == keys::InputKind::wheel)
            capture_wheel(state.finding, editor, event);
        return state.finding.chord ? redrawn() : EditorResult{};
    }
    if (state.prompt != Prompt::capture || state.capture.state != CaptureState::waiting)
        return {};
    if (event.kind == keys::InputKind::key) {
        const CaptureEvent happened = capture_key(state.capture, editor, event);
        if (happened == CaptureEvent::cancelled) {
            close_prompt(state);
            return redrawn();
        }
        if (happened == CaptureEvent::changed) {
            focus_finished(editor, state);
            return redrawn();
        }
        return {};
    }
    if (event.kind == keys::InputKind::button) {
        const bool had = state.capture.chord.has_value();
        capture_button(state.capture, editor, event);
        if (!had && state.capture.chord) {
            focus_finished(editor, state);
            return redrawn();
        }
        return {};
    }
    if (event.kind == keys::InputKind::wheel) {
        const bool had = state.capture.chord.has_value();
        capture_wheel(state.capture, editor, event);
        if (!had && state.capture.chord) {
            focus_finished(editor, state);
            return redrawn();
        }
        return {};
    }
    return {};
}

EditorResult editor_capture_tick(Editor& editor, ScreenState& state, uint64_t now_ms) {
    if (state.prompt == Prompt::find) {
        if (state.finding.chord || state.finding.escape_down_ms == 0)
            return {};
        capture_tick(state.finding, editor, now_ms);
        return state.finding.chord ? redrawn() : EditorResult{};
    }
    if (state.prompt != Prompt::capture || state.capture.state != CaptureState::waiting)
        return {};
    if (state.capture.escape_down_ms == 0)
        return {};
    capture_tick(state.capture, editor, now_ms);
    if (state.capture.state == CaptureState::waiting)
        return {};
    focus_finished(editor, state);
    return redrawn();
}

} // namespace oa::ui::key_editor
