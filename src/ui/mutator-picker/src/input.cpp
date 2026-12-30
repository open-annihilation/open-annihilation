// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker's input: what a press, a drag, a key, typed text, the
// wheel and the controller mean for the model. The panes, the drop-down, the
// list's moves and the focus are both pickers' (picker_screen/input.hpp). A
// drop, a switch and a move go through the model, which keeps the order.
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/base/game_math/wrap.hpp"

#include "internal.hpp"
#include "screen_controls.hpp"

#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/picker_screen/input.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace oa::ui::mutator_picker {

using namespace picker_screen;

namespace {

/// How far a mouse moves, in points, before a grip becomes a drag.
constexpr int32_t mouse_drag_points = 3;
/// How close to the list's edge, in points, the pointer scrolls while dragging.
constexpr int32_t scroll_edge = 16;

using Hold = ScreenState::PointerHold;
using Bar = ScreenState::Bar;

using oa::base::game_math::wrap_abs;

/// How far a notch of the wheel moves the details, in points.
constexpr int32_t details_step = kit::compact_metrics.list_row_height;

/// Returns a result that only redraws.
///
/// @param redraw whether the screen changed
/// @return the result
ScreenResult redrawn(bool redraw = true) {
    return {PickerAction::none, {}, redraw};
}

/// Ends a drag and whatever else is held. Changes nothing in the model.
///
/// @param[in,out] state the screen's state
void end_hold(ScreenState& state) {
    state.drag.reset();
    picker_screen::end_hold(state);
}

/// Returns the mutator id of a row, a grip or a switch.
///
/// @param picker the picker
/// @param id the control
/// @return the mutator's id; empty when the control is not one of those
std::string row_id_of(const Picker& picker, kit::ControlId id) {
    int32_t place = band_place(id, controls::first_row, controls::first_grip);
    if (place < 0)
        place = band_place(id, controls::first_grip, controls::first_switch);
    if (place < 0)
        place = band_place(id, controls::first_switch, controls::first_option);
    if (place < 0)
        return {};
    const std::vector<Row> shown = rows(picker);
    const auto index = static_cast<std::size_t>(place);
    if (index >= shown.size())
        return {};
    return shown[index].id;
}

/// Tells whether a control is a part of one of the layout's groups: the
/// filter pills or the tag pills.
///
/// @param list the display list
/// @param id the control
/// @return true for a part of a group
bool group_part(const kit::DisplayList& list, kit::ControlId id) {
    for (const kit::Composite& group : list.composites) {
        if (std::find(group.parts.begin(), group.parts.end(), id) != group.parts.end())
            return true;
    }
    return false;
}

/// Scrolls the list so the selected row shows whole.
///
/// @param picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
void show_selected(const Picker& picker, ScreenState& state, const kit::DisplayList& list) {
    if (!picker.selected)
        return;
    if (const std::optional<std::size_t> place = row_place(rows(picker), *picker.selected))
        show_row(state, list, *place);
}

/// Selects a row. A new selection closes a menu and shows the details from
/// their top. The keys scroll the list until the row shows. A pointer press
/// does not, so the control under the pointer stays where it was.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the mutator's id
/// @param reveal true when the list scrolls the row into view
void select_row(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, std::string id, bool reveal
) {
    const bool same = picker.selected == id;
    picker.selected = std::move(id);
    if (same)
        return;
    state.details_scroll = 0;
    state.menu = Menu::none;
    if (reveal)
        show_selected(picker, state, list);
}

/// Moves the selected row through the shown rows, On then Off, by a key.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param pressed the key
/// @return true when the selection changed
bool move_selection(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Key pressed
) {
    const std::vector<Row> shown = rows(picker);
    const std::optional<std::size_t> place =
        picker.selected ? row_place(shown, *picker.selected) : std::nullopt;
    const std::optional<std::size_t> next = moved_row(list, pressed, shown.size(), place);
    if (next)
        select_row(picker, state, list, shown[*next].id, true);
    return next.has_value();
}

/// Returns the On ids that were not on before and are not installed.
///
/// @param picker the picker
/// @param before the On ids before the change, top to bottom
/// @return the new ones, in the On list's order
std::vector<std::string>
gained_uninstalled(const Picker& picker, const std::vector<std::string>& before) {
    std::vector<std::string> gained;
    for (const std::string& id : detail::on_ids(picker)) {
        if (detail::listed(before, id))
            continue;
        const Mutator* mutator = detail::find_mutator(picker, id);
        if (mutator != nullptr && !mutator->installed)
            gained.push_back(id);
    }
    return gained;
}

/// The question, or the mutators a switch just brought that are not installed.
///
/// @param picker the picker
/// @param before the On ids before the change
/// @param asked the question, when switching off asked one
/// @return what the host is to do
ScreenResult switched(
    const Picker& picker,
    const std::vector<std::string>& before,
    const std::optional<TurnOff>& asked
) {
    ScreenResult answered = redrawn();
    if (asked) {
        answered.action = PickerAction::ask_turn_off;
        answered.ids.push_back(asked->id);
        for (const std::string& dependant : asked->dependants)
            answered.ids.push_back(dependant);
        return answered;
    }
    answered.ids = gained_uninstalled(picker, before);
    if (!answered.ids.empty())
        answered.action = PickerAction::get;
    return answered;
}

/// Flips a row's switch through the model.
///
/// @param[in,out] picker the picker
/// @param id the mutator's id
/// @return what the host is to do
ScreenResult flip_switch(Picker& picker, std::string_view id) {
    const std::vector<std::string> before = detail::on_ids(picker);
    const std::vector<Row> shown = rows(picker);
    bool on = false;
    bool found = false;
    for (const Row& row : shown) {
        if (row.id != id)
            continue;
        on = row.on;
        found = true;
    }
    if (!found)
        return redrawn();
    if (on)
        return switched(picker, before, switch_off(picker, id));
    std::ignore = switch_on(picker, id);
    return switched(picker, before, std::nullopt);
}

/// Returns the value an On mutator holds for an option.
///
/// @param picker the picker
/// @param id the mutator's id
/// @param option the option's id
/// @return the value; empty when the mutator is off
std::string value_now(const Picker& picker, std::string_view id, std::string_view option) {
    const std::optional<std::size_t> at = detail::on_index(picker, id);
    return at ? detail::chosen_value(picker.on[*at], option) : std::string{};
}

/// Sets an option when the value changes, and answers check only then.
///
/// @param[in,out] picker the picker
/// @param id the mutator's id
/// @param option the option's id
/// @param value the value
/// @return what the host is to do
ScreenResult assign_option(Picker& picker, std::string id, std::string option, std::string value) {
    const std::string before = value_now(picker, id, option);
    const bool kept = set_option(picker, id, option, value);
    ScreenResult answered = redrawn();
    if (kept && before != value_now(picker, id, option)) {
        answered.action = PickerAction::check;
        answered.ids.push_back(std::move(id));
    }
    return answered;
}

/// The selected mutator's option for a control.
///
/// @param picker the picker
/// @param id the control
/// @return the option; null when the control is not one, or the mutator is off
const OptionSpec* option_of(const Picker& picker, kit::ControlId id) {
    const int32_t place = band_place(id, controls::first_option, controls::first_tag_pill);
    if (place < 0 || !picker.selected)
        return nullptr;
    const Mutator* mutator = detail::find_mutator(picker, *picker.selected);
    if (mutator == nullptr || !detail::on_index(picker, mutator->id))
        return nullptr;
    const auto index = static_cast<std::size_t>(place);
    if (index >= mutator->options.size())
        return nullptr;
    return &mutator->options[index];
}

/// Sets a level strip's level. A level past the ones offered is ignored.
///
/// @param[in,out] picker the picker
/// @param list the display list
/// @param id the control
/// @param level the level
/// @return what the host is to do
ScreenResult
set_level(Picker& picker, const kit::DisplayList& list, kit::ControlId id, std::size_t level) {
    if (id == controls::clash) {
        if (!picker.selected)
            return redrawn();
        const Clash mode = level == 0 ? Clash::add : Clash::replace;
        std::optional<Clash> before;
        if (const std::optional<std::size_t> at = detail::on_index(picker, *picker.selected))
            before = picker.on[*at].clash;
        const bool kept = set_clash(picker, *picker.selected, mode);
        std::optional<Clash> after = before;
        if (const std::optional<std::size_t> at = detail::on_index(picker, *picker.selected))
            after = picker.on[*at].clash;
        ScreenResult answered = redrawn();
        if (kept && before != after) {
            answered.action = PickerAction::check;
            answered.ids.push_back(*picker.selected);
        }
        return answered;
    }
    const OptionSpec* spec = option_of(picker, id);
    const kit::Item* item = levels_item(list, id);
    if (spec == nullptr || item == nullptr || !picker.selected)
        return redrawn();
    const auto* look = std::get_if<kit::LevelsLook>(&item->look);
    if (look == nullptr || level >= look->offered || level >= spec->values.size())
        return redrawn();
    return assign_option(picker, *picker.selected, spec->id, spec->values[level]);
}

/// Steps a level strip by one level, staying inside the ones offered.
///
/// @param[in,out] picker the picker
/// @param list the display list
/// @param id the control
/// @param toward_right true for the level on the right
/// @return what the host is to do
ScreenResult
step_levels(Picker& picker, const kit::DisplayList& list, kit::ControlId id, bool toward_right) {
    const kit::Item* item = levels_item(list, id);
    if (item == nullptr)
        return {};
    const auto* look = std::get_if<kit::LevelsLook>(&item->look);
    if (look == nullptr || look->offered == 0)
        return {};
    std::size_t level = look->chosen;
    if (toward_right) {
        if (level + 1 >= look->offered)
            return {};
        ++level;
    } else if (level == 0) {
        return {};
    } else {
        --level;
    }
    return set_level(picker, list, id, level);
}

/// Sets a slider's stop.
///
/// @param[in,out] picker the picker
/// @param list the display list
/// @param id the control
/// @param stop the stop
/// @return what the host is to do
ScreenResult
set_stop(Picker& picker, const kit::DisplayList& list, kit::ControlId id, int32_t stop) {
    const OptionSpec* spec = option_of(picker, id);
    const kit::Item* item = slider_item(list, id);
    if (spec == nullptr || item == nullptr || !picker.selected)
        return redrawn();
    const auto* look = std::get_if<kit::SliderLook>(&item->look);
    if (look == nullptr || look->stops < 2)
        return redrawn();
    const std::vector<std::string> stops = number_values(*spec);
    if (stops.size() < 2)
        return redrawn();
    const int32_t last = as_int(stops.size()) - 1;
    const int32_t clamped = std::clamp(stop, int32_t{0}, last);
    return assign_option(
        picker, *picker.selected, spec->id, stops[static_cast<std::size_t>(clamped)]
    );
}

/// Moves a slider's knob to the column under the pointer.
///
/// @param[in,out] picker the picker
/// @param list the display list
/// @param id the control
/// @param column the column
/// @return what the host is to do
ScreenResult
drag_slider(Picker& picker, const kit::DisplayList& list, kit::ControlId id, int32_t column) {
    const kit::Control* control = kit::control_of(list, id);
    const kit::Item* item = slider_item(list, id);
    if (control == nullptr || item == nullptr)
        return redrawn();
    const auto* look = std::get_if<kit::SliderLook>(&item->look);
    if (look == nullptr)
        return redrawn();
    return set_stop(picker, list, id, kit::stop_at(control->rect, column, look->stops));
}

/// Flips a toggle option.
///
/// @param[in,out] picker the picker
/// @param id the control
/// @return what the host is to do
ScreenResult flip_option(Picker& picker, kit::ControlId id) {
    const OptionSpec* spec = option_of(picker, id);
    if (spec == nullptr || spec->values.size() < 2 || !picker.selected)
        return redrawn();
    const std::string current = value_now(picker, *picker.selected, spec->id);
    const std::string& value = current == spec->values[1] ? spec->values[0] : spec->values[1];
    return assign_option(picker, *picker.selected, spec->id, value);
}

/// Sets a toggle to its left or right value.
///
/// @param[in,out] picker the picker
/// @param id the control
/// @param right true for the right value
/// @return what the host is to do
ScreenResult set_toggle(Picker& picker, kit::ControlId id, bool right) {
    const OptionSpec* spec = option_of(picker, id);
    if (spec == nullptr || spec->values.empty() || !picker.selected)
        return {};
    const std::size_t index = right && spec->values.size() > 1 ? std::size_t{1} : std::size_t{0};
    return assign_option(picker, *picker.selected, spec->id, spec->values[index]);
}

/// Cycles a closed choice's value.
///
/// @param[in,out] picker the picker
/// @param id the control
/// @param toward_right true for the next value
/// @return what the host is to do
ScreenResult cycle_choice(Picker& picker, kit::ControlId id, bool toward_right) {
    const OptionSpec* spec = option_of(picker, id);
    if (spec == nullptr || spec->values.empty() || !picker.selected)
        return {};
    const std::string current = value_now(picker, *picker.selected, spec->id);
    std::size_t index = 0;
    for (std::size_t place = 0; place < spec->values.size(); ++place) {
        if (spec->values[place] == current)
            index = place;
    }
    const std::size_t last = spec->values.size() - 1;
    if (toward_right)
        index = index == last ? 0 : index + 1;
    else
        index = index == 0 ? last : index - 1;
    return assign_option(picker, *picker.selected, spec->id, spec->values[index]);
}

/// The focus the details page takes when the keys opened it.
///
/// @param picker the picker
/// @return the control
kit::ControlId page_focus(const Picker& picker) {
    if (picker.inputs.read_only)
        return controls::done;
    if (!picker.selected)
        return controls::back;
    const Mutator* mutator = detail::find_mutator(picker, *picker.selected);
    if (mutator != nullptr && detail::on_index(picker, mutator->id)) {
        if (!mutator->options.empty())
            return controls::first_option;
        if (mutator->brings)
            return controls::clash;
    }
    return controls::back;
}

/// Opens Compact's details page.
///
/// @param picker the picker
/// @param[in,out] state the screen's state
/// @return what the host is to do
ScreenResult open_page(const Picker& picker, ScreenState& state) {
    if (!picker.selected || detail::find_mutator(picker, *picker.selected) == nullptr)
        return {};
    state.details_page = true;
    state.details_scroll = 0;
    state.menu = Menu::none;
    if (state.interaction.focus_shown)
        take_focus(state, page_focus(picker));
    return redrawn();
}

/// Applies a search the field now holds: the model's query matches it, the
/// list starts at the top and then shows the selection.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
void apply_query(Picker& picker, ScreenState& state, const kit::DisplayList& list) {
    picker.query = state.search.text;
    state.menu = Menu::none;
    state.list_scroll = 0;
    show_selected(picker, state, list);
}

/// Moves the focus to the list when the focused control is gone.
///
/// @param[in,out] state the screen's state
/// @param list the display list
void repair_focus(ScreenState& state, const kit::DisplayList& list) {
    if (state.interaction.focused == kit::no_control)
        return;
    if (kit::control_of(list, state.interaction.focused) != nullptr)
        return;
    if (kit::control_of(list, controls::list) != nullptr)
        state.interaction.focused = controls::list;
    else
        state.interaction.focused =
            list.tab_order.empty() ? kit::no_control : list.tab_order.front();
}

/// How many tags the TAGS menu holds: the ones with no pill.
///
/// @param picker the picker
/// @param list the display list
/// @return the count
int32_t overflow_count(const Picker& picker, const kit::DisplayList& list) {
    const std::vector<std::string> tags = tags_shown(picker);
    int32_t count = 0;
    for (std::size_t index = 0; index < tags.size(); ++index) {
        const kit::ControlId id = controls::first_tag_pill + as_int(index);
        if (kit::control_of(list, id) == nullptr)
            ++count;
    }
    return count;
}

/// Returns one overflow tag.
///
/// @param picker the picker
/// @param list the display list
/// @param place the item's place in the menu
/// @return the tag; empty when the place is not one
std::string overflow_tag(const Picker& picker, const kit::DisplayList& list, int32_t place) {
    if (place < 0)
        return {};
    const std::vector<std::string> tags = tags_shown(picker);
    int32_t seen = 0;
    for (std::size_t index = 0; index < tags.size(); ++index) {
        const kit::ControlId id = controls::first_tag_pill + as_int(index);
        if (kit::control_of(list, id) != nullptr)
            continue;
        if (seen == place)
            return tags[index];
        ++seen;
    }
    return {};
}

/// How many items a filter or TAGS menu has. A choice is counted by the open menu.
///
/// @param picker the picker
/// @param which the menu
/// @param list the display list
/// @return the count; 0 for a choice or no menu
int32_t menu_count_of(const Picker& picker, Menu which, const kit::DisplayList& list) {
    switch (which) {
    case Menu::filter:
        return 3 + as_int(tags_shown(picker).size());
    case Menu::tags:
        return overflow_count(picker, list);
    case Menu::choice:
    case Menu::none:
        break;
    }
    return 0;
}

/// Returns the option whose drop-down is open.
///
/// @param picker the picker
/// @param state the screen's state
/// @return the option; null when no option's is open or the option has gone
const OptionSpec* menu_option(const Picker& picker, const ScreenState& state) {
    if (state.menu != Menu::choice || !picker.selected)
        return nullptr;
    const Mutator* mutator = detail::find_mutator(picker, *picker.selected);
    if (mutator == nullptr)
        return nullptr;
    for (const OptionSpec& spec : mutator->options) {
        if (spec.id == state.menu_option)
            return &spec;
    }
    return nullptr;
}

/// How many items the open menu has.
///
/// @param picker the picker
/// @param state the screen's state
/// @param list the display list
/// @return the count
int32_t menu_count(const Picker& picker, const ScreenState& state, const kit::DisplayList& list) {
    if (const OptionSpec* spec = menu_option(picker, state))
        return as_int(spec->values.size());
    return menu_count_of(picker, state.menu, list);
}

/// Returns the control the open menu belongs to.
///
/// @param picker the picker
/// @param state the screen's state
/// @return the control; none when no menu is open
kit::ControlId menu_field(const Picker& picker, const ScreenState& state) {
    if (state.menu == Menu::filter)
        return controls::filter;
    if (state.menu == Menu::tags)
        return controls::tags;
    const OptionSpec* spec = menu_option(picker, state);
    if (spec == nullptr)
        return kit::no_control;
    const Mutator* mutator = detail::find_mutator(picker, *picker.selected);
    return controls::first_option + static_cast<kit::ControlId>(spec - mutator->options.data());
}

/// Sets the filter. A status item also clears the tag. The list starts at
/// the top and then shows the selection.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param which the filter
/// @param clear_tag true when the tag is cleared
void set_filter_to(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, Filter which, bool clear_tag
) {
    const bool changed = picker.filter != which || (clear_tag && !picker.tag.empty());
    picker.filter = which;
    if (clear_tag)
        picker.tag.clear();
    state.menu = Menu::none;
    if (!changed)
        return;
    state.list_scroll = 0;
    show_selected(picker, state, list);
}

/// Sets the tag, or clears it when it is that tag already.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param tag the tag
void toggle_tag(Picker& picker, ScreenState& state, const kit::DisplayList& list, std::string tag) {
    if (tag.empty()) {
        state.menu = Menu::none;
        return;
    }
    if (picker.tag == tag)
        picker.tag.clear();
    else
        picker.tag = std::move(tag);
    state.menu = Menu::none;
    state.list_scroll = 0;
    show_selected(picker, state, list);
}

/// Does what choosing a menu item asks.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param place the item
/// @return what the host is to do
ScreenResult
choose_item(Picker& picker, ScreenState& state, const kit::DisplayList& list, int32_t place) {
    const Menu which = state.menu;
    const int32_t count = menu_count(picker, state, list);
    if (place < 0 || place >= count) {
        state.menu = Menu::none;
        return redrawn();
    }
    if (which == Menu::filter) {
        if (place < 3) {
            const Filter filters[] = {Filter::all, Filter::installed, Filter::downloads};
            set_filter_to(picker, state, list, filters[place], true);
        } else {
            const std::vector<std::string> tags = tags_shown(picker);
            const auto index = static_cast<std::size_t>(place - 3);
            if (index < tags.size())
                toggle_tag(picker, state, list, tags[index]);
            else
                state.menu = Menu::none;
        }
        return redrawn();
    }
    if (which == Menu::tags) {
        toggle_tag(picker, state, list, overflow_tag(picker, list, place));
        return redrawn();
    }
    const OptionSpec* spec = menu_option(picker, state);
    state.menu = Menu::none;
    if (spec == nullptr)
        return redrawn();
    const auto index = static_cast<std::size_t>(place);
    return assign_option(picker, *picker.selected, spec->id, spec->values[index]);
}

/// The item a filter or TAGS menu would mark. The menu need not be open.
///
/// @param picker the picker
/// @param which the menu
/// @param list the display list
/// @return the item; 0 for a choice or no menu
int32_t chosen_in(const Picker& picker, Menu which, const kit::DisplayList& list) {
    if (which == Menu::filter) {
        int32_t chosen = 0;
        if (picker.filter == Filter::installed)
            chosen = 1;
        else if (picker.filter == Filter::downloads)
            chosen = 2;
        if (!picker.tag.empty()) {
            const std::vector<std::string> tags = tags_shown(picker);
            for (std::size_t index = 0; index < tags.size(); ++index) {
                if (tags[index] == picker.tag)
                    chosen = 3 + as_int(index);
            }
        }
        return chosen;
    }
    if (which == Menu::tags) {
        const std::vector<std::string> tags = tags_shown(picker);
        int32_t seen = 0;
        for (std::size_t index = 0; index < tags.size(); ++index) {
            const kit::ControlId id = controls::first_tag_pill + as_int(index);
            if (kit::control_of(list, id) != nullptr)
                continue;
            if (tags[index] == picker.tag)
                return seen;
            ++seen;
        }
    }
    return 0;
}

/// The item a menu marks when it opens.
///
/// @param picker the picker
/// @param state the screen's state
/// @param list the display list
/// @return the item
int32_t chosen_item(const Picker& picker, const ScreenState& state, const kit::DisplayList& list) {
    const OptionSpec* spec = menu_option(picker, state);
    if (spec == nullptr)
        return chosen_in(picker, state.menu, list);
    const std::string current = value_now(picker, *picker.selected, spec->id);
    for (std::size_t index = 0; index < spec->values.size(); ++index) {
        if (spec->values[index] == current)
            return as_int(index);
    }
    return 0;
}

/// Opens a menu, or closes it when that menu is open.
///
/// @param picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param which the menu
/// @param option the option, when `which` is a choice
/// @return what the host is to do
ScreenResult toggle_menu(
    const Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    Menu which,
    std::string option
) {
    if (state.menu == which && (which != Menu::choice || state.menu_option == option)) {
        state.menu = Menu::none;
        return redrawn();
    }
    state.menu = which;
    state.menu_option = std::move(option);
    state.menu_first = 0;
    state.menu_marked = -1;
    mark_item(state, menu_count(picker, state, list), chosen_item(picker, state, list));
    return redrawn();
}

/// Takes a key while a menu is open. Tab closes it and moves on.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param pressed the key
/// @return what the host is to do; none when the key goes on
std::optional<ScreenResult>
menu_key(Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    switch (pressed) {
    case kit::Key::escape:
        state.menu = Menu::none;
        return redrawn();
    case kit::Key::enter:
    case kit::Key::space:
        return choose_item(picker, state, list, state.menu_marked);
    case kit::Key::tab:
    case kit::Key::back_tab:
        state.menu = Menu::none;
        return std::nullopt;
    default:
        return redrawn(move_mark(state, menu_count(picker, state, list), pressed));
    }
}

/// One gap a drag can land in.
struct Gap {
    int32_t y{};    ///< the line, in window points
    Drop where{};   ///< where a drop there lands
    bool current{}; ///< the dragged row already lands here
};

/// The gaps among the On rows and the Off section.
///
/// A gap at an On row's top is that place. The gap under the last On row is
/// the end. The Off section is its heading, or the last On row's bottom
/// when the list draws no Off heading.
///
/// @param picker the picker
/// @param list the display list
/// @param dragged the mutator being dragged
/// @return the gaps
std::vector<Gap>
gaps_of(const Picker& picker, const kit::DisplayList& list, std::string_view dragged) {
    std::vector<Gap> gaps;
    const std::vector<Row> shown = rows(picker);
    const PaneScroll scroll = list_scroll_of(list);
    int32_t last_bottom = 0;
    bool any_on = false;
    std::size_t on_index = 0;
    for (std::size_t place = 0; place < shown.size(); ++place) {
        if (!shown[place].on)
            continue;
        const kit::Control* control = kit::control_of(list, controls::first_row + as_int(place));
        if (control == nullptr)
            continue;
        Gap gap;
        gap.y = control->rect.y;
        gap.where.into_on = true;
        gap.where.place = on_index;
        gaps.push_back(gap);
        last_bottom = control->rect.y + control->rect.height;
        any_on = true;
        ++on_index;
    }
    if (any_on) {
        Gap end;
        end.y = last_bottom;
        end.where.into_on = true;
        end.where.place = on_index;
        gaps.push_back(end);
    }
    int32_t off_y = any_on ? last_bottom : 0;
    bool off_found = false;
    int32_t lower_heading = 0;
    int32_t headings = 0;
    if (scroll.ok) {
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::heading || !same_rect(item.clip, scroll.port))
                continue;
            if (headings == 0 || item.rect.y > lower_heading)
                lower_heading = item.rect.y;
            ++headings;
        }
    }
    if (headings >= 2 || (headings == 1 && !any_on)) {
        off_y = lower_heading;
        off_found = true;
    } else if (any_on) {
        off_found = true;
    }
    if (off_found) {
        Gap off;
        off.y = off_y;
        off.where.into_on = false;
        gaps.push_back(off);
    }
    const std::optional<std::size_t> on_at = detail::on_index(picker, dragged);
    for (Gap& gap : gaps) {
        if (on_at)
            gap.current = gap.where.into_on && gap.where.place == *on_at;
        else
            gap.current = !gap.where.into_on;
    }
    return gaps;
}

/// The gap nearest a row of the list.
///
/// Equal distances keep the gap the dragged row already lands in.
///
/// @param picker the picker
/// @param list the display list
/// @param dragged the mutator
/// @param pointer_y the row the pointer is on, after a scroll in this event
/// @return the gap; none when the list has nowhere to land
std::optional<Drop> nearest_gap(
    const Picker& picker, const kit::DisplayList& list, std::string_view dragged, int32_t pointer_y
) {
    const std::vector<Gap> gaps = gaps_of(picker, list, dragged);
    std::optional<Drop> nearest;
    int32_t best = 0;
    bool current = false;
    for (const Gap& gap : gaps) {
        const int32_t distance = wrap_abs(gap.y - pointer_y);
        if (!nearest || distance < best || (distance == best && gap.current && !current)) {
            nearest = gap.where;
            best = distance;
            current = gap.current;
        }
    }
    return nearest;
}

/// Scrolls the list one row when the pointer is within 16 points of its top
/// or bottom edge.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
/// @return how far the offset moved, in points; the list on screen has not
///     moved yet
int32_t auto_scroll(ScreenState& state, const kit::DisplayList& list, kit::Point at) {
    const PaneScroll scroll = list_scroll_of(list);
    if (!scroll.ok || scroll.step <= 0 || scroll.limit <= 0)
        return 0;
    const int32_t from_top = wrap_abs(at.y - scroll.port.y);
    const int32_t from_bottom = wrap_abs(at.y - (scroll.port.y + scroll.port.height));
    int32_t delta = 0;
    if (from_top <= scroll_edge && from_bottom <= scroll_edge)
        delta = from_top <= from_bottom ? -1 : 1;
    else if (from_top <= scroll_edge)
        delta = -1;
    else if (from_bottom <= scroll_edge)
        delta = 1;
    if (delta == 0)
        return 0;
    const int32_t next = std::clamp(scroll.offset + delta * scroll.step, int32_t{0}, scroll.limit);
    if (next == scroll.offset)
        return 0;
    state.list_scroll = next;
    return next - scroll.offset;
}

/// Follows a drag: the row's top, the nearest gap, and one row of scrolling.
///
/// @param[in,out] state the screen's state
/// @param picker the picker
/// @param list the display list
/// @param at the pointer
void follow_drag(
    ScreenState& state, const Picker& picker, const kit::DisplayList& list, kit::Point at
) {
    if (!state.drag)
        return;
    const std::vector<Row> shown = rows(picker);
    bool found = false;
    for (const Row& row : shown) {
        if (row.id == state.drag->id)
            found = true;
    }
    if (!found) {
        end_hold(state);
        return;
    }
    state.drag->y = at.y - state.hold.grab;
    const PaneScroll scroll = list_scroll_of(list);
    if (!scroll.ok || !kit::contains(scroll.port, at)) {
        state.drag->target.reset();
        return;
    }
    const int32_t shifted = auto_scroll(state, list, at);
    state.drag->target = nearest_gap(picker, list, state.drag->id, at.y + shifted);
}

/// Drops a dragged row through the model.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
/// @return what the host is to do
ScreenResult
release_drag(Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Point at) {
    if (!state.drag) {
        end_hold(state);
        return redrawn();
    }
    const std::string id = state.drag->id;
    const PaneScroll scroll = list_scroll_of(list);
    const bool inside = scroll.ok && kit::contains(scroll.port, at);
    std::optional<Drop> where;
    if (inside)
        where = nearest_gap(picker, list, id, at.y);
    end_hold(state);
    if (!inside || !where)
        return redrawn();
    const std::vector<Row> shown = rows(picker);
    bool found = false;
    for (const Row& row : shown) {
        if (row.id == id)
            found = true;
    }
    if (!found)
        return redrawn();
    const std::vector<std::string> before = detail::on_ids(picker);
    const std::optional<TurnOff> asked = drop(picker, id, *where);
    return switched(picker, before, asked);
}

/// Starts a drag from a grip, or remembers the press until the mouse moves.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the grip
/// @param at the pointer
/// @param finger true for a finger, which drags at once
void take_grip(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::ControlId id,
    kit::Point at,
    bool finger
) {
    const std::string row_id = row_id_of(picker, id);
    if (row_id.empty())
        return;
    const kit::Control* control = kit::control_of(list, id);
    if (control == nullptr || !control->enabled)
        return;
    select_row(picker, state, list, row_id, false);
    int32_t top = at.y;
    const int32_t place = band_place(id, controls::first_grip, controls::first_switch);
    if (place >= 0) {
        const kit::Control* row = kit::control_of(list, controls::first_row + place);
        if (row != nullptr)
            top = row->rect.y;
    }
    state.hold.kind = Hold::Kind::grip;
    state.hold.from = at;
    state.hold.grab = at.y - top;
    state.hold.control = id;
    if (!finger)
        return;
    DragShown shown;
    shown.id = row_id;
    shown.y = top;
    state.drag = std::move(shown);
    follow_drag(state, picker, list, at);
}

/// Takes a pointer's move while a grip is held: past a few points it drags
/// the row, and outside the window it lets the row go.
///
/// @param picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
/// @return what the host is to do
ScreenResult
move_grip(const Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Point at) {
    if (!inside_window(list, at)) {
        end_hold(state);
        return redrawn();
    }
    if (!state.drag) {
        const int32_t across = wrap_abs(at.x - state.hold.from.x);
        const int32_t along = wrap_abs(at.y - state.hold.from.y);
        DragShown shown;
        shown.id = row_id_of(picker, state.hold.control);
        shown.y = at.y - state.hold.grab;
        if (std::max(across, along) >= mouse_drag_points && !shown.id.empty())
            state.drag = std::move(shown);
    }
    follow_drag(state, picker, list, at);
    return redrawn(holding(state));
}

/// Tells whether USE THESE can be pressed now.
///
/// @param list the display list
/// @return true when it is shown and enabled
bool can_use(const kit::DisplayList& list) {
    const kit::Control* control = kit::control_of(list, controls::use);
    return control != nullptr && control->enabled;
}

/// What a press on a control does, once it is released over that control.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the control
/// @param at the point of the release; none for a key
/// @param finger true when a finger pressed it
/// @return what the host is to do
ScreenResult activate(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::ControlId id,
    std::optional<kit::Point> at,
    bool finger
) {
    if (menu_item_control(id))
        return choose_item(picker, state, list, id - controls::first_menu_item);
    const std::string row_id = row_id_of(picker, id);
    if (band_place(id, controls::first_row, controls::first_grip) >= 0 && !row_id.empty()) {
        select_row(picker, state, list, row_id, false);
        return redrawn();
    }
    if (band_place(id, controls::first_grip, controls::first_switch) >= 0)
        return redrawn();
    if (band_place(id, controls::first_switch, controls::first_option) >= 0 && !row_id.empty()) {
        select_row(picker, state, list, row_id, false);
        return flip_switch(picker, row_id);
    }
    if (id == controls::clash || option_of(picker, id) != nullptr) {
        const kit::Control* control = kit::control_of(list, id);
        if (control == nullptr)
            return redrawn();
        if (control->kind == kit::ControlKind::levels && at) {
            const std::optional<std::size_t> level = level_under(list, id, *at);
            if (!level)
                return redrawn();
            return set_level(picker, list, id, *level);
        }
        if (control->kind == kit::ControlKind::toggle)
            return flip_option(picker, id);
        if (control->kind == kit::ControlKind::choice) {
            std::string option;
            if (const OptionSpec* spec = option_of(picker, id))
                option = spec->id;
            return toggle_menu(picker, state, list, Menu::choice, std::move(option));
        }
        return redrawn();
    }
    if (id == controls::up || id == controls::down) {
        if (!picker.selected)
            return redrawn();
        if (id == controls::up)
            std::ignore = move_up(picker, *picker.selected);
        else
            std::ignore = move_down(picker, *picker.selected);
        show_selected(picker, state, list);
        return redrawn();
    }
    if (id == controls::details)
        return open_page(picker, state);
    if (id == controls::back) {
        leave_page(state);
        return redrawn();
    }
    if (id == controls::cancel || id == controls::done || id == controls::close_mark)
        return {PickerAction::cancel, {}, true};
    if (id == controls::use)
        return {can_use(list) ? PickerAction::use : PickerAction::none, {}, true};
    if (id == controls::filter)
        return toggle_menu(picker, state, list, Menu::filter, {});
    if (id == controls::tags)
        return toggle_menu(picker, state, list, Menu::tags, {});
    if (id == controls::filter_all)
        set_filter_to(picker, state, list, Filter::all, false);
    else if (id == controls::filter_installed)
        set_filter_to(picker, state, list, Filter::installed, false);
    else if (id == controls::filter_downloads)
        set_filter_to(picker, state, list, Filter::downloads, false);
    else if (band_place(id, controls::first_tag_pill, controls::first_menu_item) >= 0) {
        const int32_t place = id - controls::first_tag_pill;
        const std::vector<std::string> tags = tags_shown(picker);
        const auto index = static_cast<std::size_t>(place);
        if (index < tags.size())
            toggle_tag(picker, state, list, tags[index]);
    } else if (id == controls::search) {
        take_focus(state, controls::search);
    } else if (finger) {
        return {};
    }
    return redrawn();
}

/// A key on a details control that takes steps.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the control
/// @param pressed the key
/// @return what the host is to do; none when the key is not one this handles
std::optional<ScreenResult> step_key(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::ControlId id,
    kit::Key pressed
) {
    const kit::Control* control = kit::control_of(list, id);
    if (control == nullptr || !control->enabled)
        return std::nullopt;
    const bool choice = control->kind == kit::ControlKind::choice;
    const bool levels = control->kind == kit::ControlKind::levels || id == controls::clash;
    const bool slider = control->kind == kit::ControlKind::slider;
    const bool toggle = control->kind == kit::ControlKind::toggle;
    if (!choice && !levels && !slider && !toggle)
        return std::nullopt;
    if (pressed == kit::Key::left || pressed == kit::Key::right) {
        const bool toward_right = pressed == kit::Key::right;
        if (levels)
            return step_levels(picker, list, id, toward_right);
        if (slider) {
            const kit::Item* item = slider_item(list, id);
            const auto* look =
                item == nullptr ? nullptr : std::get_if<kit::SliderLook>(&item->look);
            if (look == nullptr)
                return ScreenResult{};
            const int32_t delta = toward_right ? 1 : -1;
            return set_stop(picker, list, id, look->stop + delta);
        }
        if (toggle)
            return set_toggle(picker, id, toward_right);
        return cycle_choice(picker, id, toward_right);
    }
    if (pressed == kit::Key::space || pressed == kit::Key::enter) {
        if (toggle)
            return flip_option(picker, id);
        if (choice) {
            std::string option;
            if (const OptionSpec* spec = option_of(picker, id))
                option = spec->id;
            return toggle_menu(picker, state, list, Menu::choice, std::move(option));
        }
        return ScreenResult{};
    }
    return std::nullopt;
}

/// Steps the filter or TAGS, so Left and Right are not trapped on a choice.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param toward_right true for the next item
/// @return what the host is to do
ScreenResult
cycle_field(Picker& picker, ScreenState& state, const kit::DisplayList& list, bool toward_right) {
    Menu which = Menu::none;
    if (state.interaction.focused == controls::filter)
        which = Menu::filter;
    else if (state.interaction.focused == controls::tags)
        which = Menu::tags;
    if (which == Menu::none)
        return {};
    const int32_t count = menu_count_of(picker, which, list);
    if (count <= 0)
        return {};
    int32_t marked = chosen_in(picker, which, list);
    if (toward_right)
        marked = marked + 1 >= count ? 0 : marked + 1;
    else
        marked = marked == 0 ? count - 1 : marked - 1;
    state.menu = which;
    state.menu_option.clear();
    return choose_item(picker, state, list, marked);
}

/// What Enter does on the list.
///
/// @param picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @return what the host is to do
ScreenResult enter_list(const Picker& picker, ScreenState& state, const kit::DisplayList& list) {
    if (kit::control_of(list, controls::details) != nullptr)
        return open_page(picker, state);
    return redrawn(focus_details(state, list));
}

/// Leaves the details page, or asks the host to close the picker.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @return what the host is to do
ScreenResult go_back(ScreenState& state, const kit::DisplayList& list) {
    if (!page_open(state, list))
        return {PickerAction::cancel, {}, false};
    leave_page(state);
    return redrawn();
}

} // namespace

std::optional<kit::Rect>
focused_field(const ScreenState& state, const kit::DisplayList& list) noexcept {
    if (!state.interaction.focus_shown || state.interaction.focused != controls::search)
        return std::nullopt;
    const kit::Control* control = kit::control_of(list, controls::search);
    if (control == nullptr)
        return std::nullopt;
    return control->rect;
}

ScreenResult picker_pointer(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    PointerKind kind,
    uint8_t button,
    kit::Point at,
    int32_t finger_reach
) {
    const bool finger = finger_reach > 0;
    if (kind == PointerKind::move) {
        if (state.hold.kind == Hold::Kind::slider)
            return drag_slider(picker, list, state.hold.control, slider_column(state, at));
        if (state.hold.kind == Hold::Kind::grip)
            return move_grip(picker, state, list, at);
        return redrawn(move_pointer(state, list, at, finger_reach));
    }
    if (button != 1)
        return {};
    if (kind == PointerKind::up) {
        if (release_hold(state))
            return redrawn();
        if (state.hold.kind == Hold::Kind::grip)
            return release_drag(picker, state, list, at);
        // A tap still has to activate. end_hold would clear the press, and
        // pointer_up would then see nothing held.
        state.hold = {};
        const kit::PointerOutcome released = kit::pointer_up(state.interaction, list, at);
        if (released.result == kit::PointerResult::activated)
            return activate(picker, state, list, released.control, released.at, finger);
        return redrawn(released.result != kit::PointerResult::none);
    }
    state.drag.reset();
    const Press pressed = press(state, list, at, finger_reach, menu_field(picker, state));
    if (pressed.taken)
        return redrawn(pressed.redraw);
    const kit::ControlId under = pressed.outcome.control;
    const kit::Control* control = kit::control_of(list, under);
    if (control != nullptr && control->enabled &&
        band_place(under, controls::first_grip, controls::first_switch) >= 0) {
        take_grip(picker, state, list, under, at, finger);
        return redrawn();
    }
    if (control != nullptr && control->enabled && control->kind == kit::ControlKind::slider &&
        option_of(picker, under) != nullptr) {
        hold_slider(state, under, at);
        return drag_slider(picker, list, under, pressed.outcome.at.x);
    }
    if (const std::string row = row_id_of(picker, under); !finger && !row.empty())
        select_row(picker, state, list, row, false);
    if (under == controls::search)
        take_focus(state, controls::search);
    if (finger && !menu_item_control(under))
        hold_finger(state, list, at);
    return redrawn(pressed.redraw || under == controls::search);
}

ScreenResult
picker_key(Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    if (holding(state)) {
        if (pressed != kit::Key::escape)
            return {};
        end_hold(state);
        return redrawn();
    }
    repair_focus(state, list);
    if (state.menu != Menu::none) {
        if (const std::optional<ScreenResult> taken = menu_key(picker, state, list, pressed))
            return *taken;
    }
    // The first stop takes the keys from the first key, with the ring hidden,
    // unless the host already opened the screen (and may have asked for the ring).
    kit::focus_opened(state.interaction, list, false);
    kit::Interaction& interaction = state.interaction;
    if (pressed != kit::Key::escape && pressed != kit::Key::yes && pressed != kit::Key::no &&
        pressed != kit::Key::info)
        kit::show_ring_for_key(interaction);
    const kit::ControlId focus = interaction.focus_shown ? interaction.focused : kit::no_control;
    const bool on_search = focus == controls::search;
    const bool on_list = focus == controls::list;
    const bool in_details = details_focused(state, list);

    switch (pressed) {
    case kit::Key::escape:
        if (on_search && !state.search.text.empty()) {
            state.search = {};
            apply_query(picker, state, list);
            return redrawn();
        }
        return go_back(state, list);
    case kit::Key::enter:
        if (on_search) {
            if (kit::control_of(list, controls::list) != nullptr)
                interaction.focused = controls::list;
            return redrawn();
        }
        if (on_list || focus == kit::no_control)
            return enter_list(picker, state, list);
        if (focus == controls::filter) {
            interaction.focus_shown = false;
            return toggle_menu(picker, state, list, Menu::filter, {});
        }
        if (focus == controls::tags) {
            interaction.focus_shown = false;
            return toggle_menu(picker, state, list, Menu::tags, {});
        }
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, focus, pressed)) {
            interaction.focus_shown = false;
            return *stepped;
        }
        break;
    case kit::Key::space:
        if (on_list) {
            if (!picker.selected)
                return {};
            return flip_switch(picker, *picker.selected);
        }
        if (focus == controls::filter)
            return toggle_menu(picker, state, list, Menu::filter, {});
        if (focus == controls::tags)
            return toggle_menu(picker, state, list, Menu::tags, {});
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, focus, pressed))
            return *stepped;
        break;
    case kit::Key::up:
    case kit::Key::down:
        if (on_list && move_selection(picker, state, list, pressed))
            return redrawn();
        break;
    case kit::Key::left:
    case kit::Key::right:
        if (on_search) {
            if (kit::edit_text(state.search, pressed))
                return redrawn();
            break;
        }
        if (focus == controls::filter || focus == controls::tags)
            return cycle_field(picker, state, list, pressed == kit::Key::right);
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, focus, pressed))
            return *stepped;
        break;
    case kit::Key::backspace:
    case kit::Key::delete_forward:
        if (on_search && kit::edit_text(state.search, pressed)) {
            apply_query(picker, state, list);
            return redrawn();
        }
        return {};
    case kit::Key::home:
    case kit::Key::end:
        if (on_search)
            return redrawn(kit::edit_text(state.search, pressed));
        // With the ring on a filter pill or a tag pill, Home and End go to
        // the first and the last pill of that group, as a group's do.
        if (!in_details && focus != kit::no_control && group_part(list, focus))
            break;
        [[fallthrough]];
    case kit::Key::page_up:
    case kit::Key::page_down:
        if (in_details)
            return redrawn(scroll_details(state, list, pressed));
        if (kit::control_of(list, controls::list) == nullptr)
            return {};
        std::ignore = move_selection(picker, state, list, pressed);
        return redrawn();
    case kit::Key::yes:
    case kit::Key::no:
    case kit::Key::info:
        return {};
    case kit::Key::tab:
    case kit::Key::back_tab:
        break;
    }

    const kit::KeyOutcome outcome = kit::key(interaction, list, pressed);
    switch (outcome.result) {
    case kit::KeyResult::none:
        return {};
    case kit::KeyResult::redraw:
        show_in_details(state, list, interaction.focused);
        return redrawn();
    case kit::KeyResult::to_control:
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, outcome.control, pressed))
            return *stepped;
        return activate(picker, state, list, outcome.control, std::nullopt, false);
    case kit::KeyResult::accept:
        return enter_list(picker, state, list);
    case kit::KeyResult::scroll:
    case kit::KeyResult::cancel:
        return {};
    }
    return {};
}

ScreenResult picker_text(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, std::string_view utf8
) {
    if (!focused_field(state, list) || !kit::insert_text(state.search, utf8))
        return {};
    apply_query(picker, state, list);
    return redrawn();
}

ScreenResult picker_wheel(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Point at, float notches
) {
    const int32_t items = menu_count(picker, state, list);
    return redrawn(turn_wheel(state, list, at, notches, items, details_step));
}

ScreenResult picker_command(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, ScreenCommand command
) {
    if (holding(state))
        end_hold(state);
    switch (command) {
    case ScreenCommand::find:
        state.details_page = false;
        state.menu = Menu::none;
        take_focus(state, controls::search);
        return redrawn();
    case ScreenCommand::back:
        if (state.menu == Menu::none)
            return go_back(state, list);
        state.menu = Menu::none;
        return redrawn();
    case ScreenCommand::flip:
        return picker.selected ? flip_switch(picker, *picker.selected) : ScreenResult{};
    case ScreenCommand::use:
        return can_use(list) ? ScreenResult{PickerAction::use, {}, true} : ScreenResult{};
    }
    return {};
}

ScreenResult
picker_stick(Picker& /*picker*/, ScreenState& state, const kit::DisplayList& list, float notches) {
    return redrawn(turn_stick(state, list, notches, details_step));
}

} // namespace oa::ui::mutator_picker
