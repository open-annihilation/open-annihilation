// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain picker's input: what a press, a key, the wheel and the
// controller mean for the model. The panes, the drop-down, the list's moves
// and the focus are both pickers' (picker_screen/input.hpp). A choice, a
// level and an option change only through the model.
#include "oa/ui/brain_picker/screen.hpp"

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
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::ui::brain_picker {

using namespace picker_screen;

namespace {

using Hold = ScreenState::PointerHold;
using Bar = ScreenState::Bar;

/// How far a notch of the wheel moves the details, in points.
constexpr int32_t details_step = kit::compact_metrics.regular_line;

/// Returns a result that only redraws.
///
/// @param redraw whether the screen changed
/// @return the result
ScreenResult redrawn(bool redraw = true) {
    return {PickerAction::none, redraw};
}

/// Returns a result that asks the host to close or to use the choice.
///
/// @param action cancel or use
/// @return the result
ScreenResult answer(PickerAction action) {
    return {action, true};
}

/// Returns the brain id of a row. Empty is the built-in player.
///
/// @param picker the picker
/// @param id the control
/// @return the id; nothing when the control is not a row
std::optional<std::string> row_id_of(const Picker& picker, kit::ControlId id) {
    const int32_t place = band_place(id, controls::first_row, controls::after_rows);
    const std::vector<Row> shown = rows(picker);
    if (place < 0 || place >= as_int(shown.size()))
        return std::nullopt;
    return shown[static_cast<std::size_t>(place)].id;
}

/// Selects a row through the model. A new selection closes a menu and shows
/// the details from their top. The keys scroll the list until the row shows.
/// A pointer press does not, so the control under the pointer stays where it
/// was. The list takes the focus, so the arrows keep moving the selection.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the brain's id; empty is the built-in player
/// @param reveal true when the list scrolls the row into view
void select_brain(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    const std::string& id,
    bool reveal
) {
    const std::string before = picker.selected;
    std::ignore = select(picker, id);
    if (picker.selected != before) {
        state.details_scroll = 0;
        close_menu(state);
        const std::optional<std::size_t> place = row_place(rows(picker), picker.selected);
        if (reveal && place)
            show_row(state, list, *place);
    }
    if (kit::control_of(list, controls::list) != nullptr)
        take_focus(state, controls::list);
}

/// Moves the selected row through the list by a key.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param pressed the key
/// @return what the host is to do; no redraw when the selection stays
ScreenResult
move_selection(Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    const std::vector<Row> shown = rows(picker);
    const std::optional<std::size_t> next =
        moved_row(list, pressed, shown.size(), row_place(shown, picker.selected));
    if (next)
        select_brain(picker, state, list, shown[*next].id, true);
    return redrawn(next.has_value());
}

/// An option of the selected brain and what the details show for it.
struct OptionNow {
    OptionSpec spec{};   ///< the option
    std::string value{}; ///< its value; empty when the details name none
};

/// Returns the option of a control.
///
/// @param picker the picker
/// @param id the control
/// @return the option; nothing when the control is not one
std::optional<OptionNow> option_of(const Picker& picker, kit::ControlId id) {
    const int32_t place = band_place(id, controls::first_option, controls::after_options);
    const Details shown = details(picker);
    if (place < 0 || place >= as_int(shown.options.size()))
        return std::nullopt;
    const auto index = static_cast<std::size_t>(place);
    return OptionNow{
        shown.options[index], index < shown.values.size() ? shown.values[index] : std::string{}
    };
}

/// Sets the chosen brain's level when the strip offers it.
///
/// @param[in,out] picker the picker
/// @param index the level's place
/// @return what the host is to do
ScreenResult set_brain_level(Picker& picker, std::size_t index) {
    const Details shown = details(picker);
    if (index < shown.levels.size())
        std::ignore = set_level(picker, shown.levels[index].id);
    return redrawn();
}

/// Sets one option of the chosen brain to one of its values.
///
/// @param[in,out] picker the picker
/// @param spec the option
/// @param index the value's place
/// @return what the host is to do
ScreenResult set_value(Picker& picker, const OptionSpec& spec, std::size_t index) {
    std::ignore = set_option(picker, spec.id, spec.values[index]);
    return redrawn();
}

/// Flips a toggle option.
///
/// @param[in,out] picker the picker
/// @param option the option
/// @return what the host is to do
ScreenResult flip_toggle(Picker& picker, const OptionNow& option) {
    if (option.spec.values.size() < 2)
        return redrawn();
    return set_value(picker, option.spec, option.value == option.spec.values[1] ? 0 : 1);
}

/// Steps a level strip or a choice strip by one, and stops at its ends.
///
/// @param[in,out] picker the picker
/// @param list the display list
/// @param id the control
/// @param toward_right true for the next value
/// @return what the host is to do
ScreenResult
step_strip(Picker& picker, const kit::DisplayList& list, kit::ControlId id, bool toward_right) {
    const kit::Item* item = levels_item(list, id);
    const auto* look = item == nullptr ? nullptr : std::get_if<kit::LevelsLook>(&item->look);
    if (look == nullptr || look->captions.empty() || look->locked)
        return {};
    const std::size_t index = look->chosen < look->captions.size() ? look->chosen : 0;
    if (toward_right ? index + 1 >= look->captions.size() : index == 0)
        return {};
    const std::size_t next = toward_right ? index + 1 : index - 1;
    if (id == controls::level)
        return set_brain_level(picker, next);
    const std::optional<OptionNow> option = option_of(picker, id);
    if (!option || next >= option->spec.values.size())
        return {};
    return set_value(picker, option->spec, next);
}

/// Moves a slider to a stop, clamped to the stops the option offers.
///
/// @param[in,out] picker the picker
/// @param id the control
/// @param stop the stop
/// @return what the host is to do
ScreenResult set_stop(Picker& picker, kit::ControlId id, int32_t stop) {
    const std::optional<OptionNow> option = option_of(picker, id);
    if (!option)
        return {};
    const std::vector<std::string> stops = number_values(option->spec);
    if (stops.size() < 2)
        return {};
    const int32_t clamped = std::clamp(stop, int32_t{0}, as_int(stops.size()) - 1);
    std::ignore = set_option(picker, option->spec.id, stops[static_cast<std::size_t>(clamped)]);
    return redrawn();
}

/// Sets "Use for every computer seat".
///
/// @param[in,out] picker the picker
/// @param on whether the choice is every computer seat's
/// @return what the host is to do
ScreenResult use_everywhere(Picker& picker, bool on) {
    std::ignore = set_every_seat(picker, on);
    return redrawn();
}

/// The focus the details page takes when the keys opened it.
///
/// @param picker the picker
/// @return the control
kit::ControlId page_focus(const Picker& picker) {
    const Details shown = details(picker);
    if (shown.level_note.empty() && !shown.levels.empty() && !shown.levels_locked)
        return controls::level;
    if (shown.chosen) {
        for (std::size_t place = 0; place < shown.options.size(); ++place) {
            const OptionSpec& spec = shown.options[place];
            if (spec.type == OptionSpec::Type::number && number_values(spec).size() < 2)
                continue;
            return controls::first_option + as_int(place);
        }
    }
    if (picker.inputs.offer_every_seat)
        return controls::every_seat;
    return controls::back;
}

/// Opens Compact's details page.
///
/// @param picker the picker
/// @param[in,out] state the screen's state
/// @return what the host is to do
ScreenResult open_page(const Picker& picker, ScreenState& state) {
    state.details_page = true;
    state.details_scroll = 0;
    close_menu(state);
    // The page's first control takes the focus whether or not the ring shows,
    // so the focus never names a control the page no longer lists. The ring
    // stays as it was: Return hides it, and a player who never pressed Tab
    // sees none.
    if (state.interaction.focused != kit::no_control) {
        state.interaction.focused = page_focus(picker);
        if (state.interaction.focus_shown)
            state.interaction.pointer_hid_ring = false;
    }
    return redrawn();
}

/// Puts the focus back on a control the layout still has, when the one it
/// held has gone.
///
/// @param[in,out] state the screen's state
/// @param list the display list
void repair_focus(ScreenState& state, const kit::DisplayList& list) {
    if (state.interaction.focused == kit::no_control)
        return;
    const kit::Control* control = kit::control_of(list, state.interaction.focused);
    if (control != nullptr && control->enabled && control->focusable)
        return;
    // A disabled or missing control cannot take the keys. Move on, and leave
    // the ring hidden when it was hidden.
    const bool shown = state.interaction.focus_shown;
    if (list.tab_order.empty()) {
        state.interaction.focused = kit::no_control;
        state.interaction.focus_shown = false;
        return;
    }
    state.interaction.focused = list.tab_order.front();
    state.interaction.focus_shown = shown;
}

/// Returns the place of the open menu's option in the details.
///
/// @param shown the details
/// @param state the screen's state
/// @return the place; nothing when no menu is open or the option has gone
std::optional<std::size_t> menu_place(const Details& shown, const ScreenState& state) {
    if (state.menu != Menu::choice)
        return std::nullopt;
    for (std::size_t place = 0; place < shown.options.size(); ++place) {
        if (shown.options[place].id == state.menu_option)
            return place;
    }
    return std::nullopt;
}

/// Returns the open menu's field.
///
/// @param picker the picker
/// @param state the screen's state
/// @return the control; none when no menu is open
kit::ControlId menu_field(const Picker& picker, const ScreenState& state) {
    const std::optional<std::size_t> place = menu_place(details(picker), state);
    return place ? controls::first_option + as_int(*place) : kit::no_control;
}

/// Returns how many items the open menu has.
///
/// @param picker the picker
/// @param state the screen's state
/// @return the items
int32_t menu_count(const Picker& picker, const ScreenState& state) {
    const Details shown = details(picker);
    const std::optional<std::size_t> place = menu_place(shown, state);
    return place ? as_int(shown.options[*place].values.size()) : 0;
}

/// Chooses an item of the open menu and closes it.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param index the item
/// @return what the host is to do
ScreenResult choose_item(Picker& picker, ScreenState& state, int32_t index) {
    const Details shown = details(picker);
    const std::optional<std::size_t> place = menu_place(shown, state);
    close_menu(state);
    if (place && index >= 0 && index < as_int(shown.options[*place].values.size()))
        return set_value(picker, shown.options[*place], static_cast<std::size_t>(index));
    return redrawn();
}

/// Opens or closes an option's drop-down.
///
/// @param[in,out] state the screen's state
/// @param option the option
/// @return what the host is to do
ScreenResult toggle_menu(ScreenState& state, const OptionNow& option) {
    if (state.menu == Menu::choice && state.menu_option == option.spec.id) {
        close_menu(state);
        return redrawn();
    }
    const std::vector<std::string>& values = option.spec.values;
    int32_t chosen = 0;
    for (std::size_t slot = 0; slot < values.size(); ++slot) {
        if (values[slot] == option.value)
            chosen = as_int(slot);
    }
    state.menu = Menu::choice;
    state.menu_option = option.spec.id;
    state.menu_first = 0;
    mark_item(state, as_int(values.size()), chosen);
    return redrawn();
}

/// Takes a key while a drop-down is open. Left and Right move its mark as Up
/// and Down do.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param pressed the key
/// @return what the host is to do; nothing when the key is not the menu's
std::optional<ScreenResult> menu_key(Picker& picker, ScreenState& state, kit::Key pressed) {
    const int32_t count = menu_count(picker, state);
    if (count <= 0 || pressed == kit::Key::escape) {
        close_menu(state);
        return redrawn();
    }
    if (state.menu_marked < 0 || state.menu_marked >= count)
        state.menu_marked = 0;
    if (pressed == kit::Key::enter || pressed == kit::Key::space)
        return choose_item(picker, state, state.menu_marked);
    if (pressed == kit::Key::left)
        pressed = kit::Key::up;
    else if (pressed == kit::Key::right)
        pressed = kit::Key::down;
    if (move_mark(state, count, pressed))
        return redrawn();
    return std::nullopt;
}

/// Drags a slider's knob to the column under the pointer.
///
/// @param[in,out] picker the picker
/// @param list the display list
/// @param id the slider
/// @param column the pointer's column
/// @return what the host is to do
ScreenResult
drag_slider(Picker& picker, const kit::DisplayList& list, kit::ControlId id, int32_t column) {
    const kit::Item* item = slider_item(list, id);
    const auto* look = item == nullptr ? nullptr : std::get_if<kit::SliderLook>(&item->look);
    if (look == nullptr || look->locked || look->stops < 2)
        return {};
    return set_stop(picker, id, kit::stop_at(item->rect, column, look->stops));
}

/// What a press on a control does, once it is released over that control.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the control
/// @param at the point of the release; none for a key
/// @return what the host is to do
ScreenResult activate(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    kit::ControlId id,
    std::optional<kit::Point> at
) {
    if (menu_item_control(id))
        return choose_item(picker, state, id - controls::first_menu_item);
    if (const std::optional<std::string> row = row_id_of(picker, id)) {
        select_brain(picker, state, list, *row, false);
        return redrawn();
    }
    // A place past any strip's when no level was pressed.
    std::size_t level = std::numeric_limits<std::size_t>::max();
    if (at)
        level = level_under(list, id, *at).value_or(level);
    if (id == controls::level)
        return set_brain_level(picker, level);
    if (id == controls::every_seat)
        return use_everywhere(picker, !picker.every_seat);
    if (const std::optional<OptionNow> option = option_of(picker, id)) {
        const kit::Control* control = kit::control_of(list, id);
        if (control == nullptr)
            return redrawn();
        if (level < option->spec.values.size())
            return set_value(picker, option->spec, level);
        if (control->kind == kit::ControlKind::toggle)
            return flip_toggle(picker, *option);
        if (control->kind == kit::ControlKind::choice)
            return toggle_menu(state, *option);
        return redrawn();
    }
    if (id == controls::details)
        return open_page(picker, state);
    if (id == controls::back)
        leave_page(state);
    if (id == controls::cancel || id == controls::close_mark)
        return answer(PickerAction::cancel);
    if (id == controls::use)
        return answer(PickerAction::use);
    return redrawn();
}

/// A key on a details control that takes steps.
///
/// @param[in,out] picker the picker
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the control
/// @param pressed the key
/// @return what the host is to do; nothing when the key is not one this handles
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
    const bool step = pressed == kit::Key::left || pressed == kit::Key::right;
    if (!step && pressed != kit::Key::space && pressed != kit::Key::enter)
        return std::nullopt;
    const bool toward_right = pressed == kit::Key::right;
    const std::optional<OptionNow> option = option_of(picker, id);
    switch (control->kind) {
    case kit::ControlKind::levels:
        return step ? step_strip(picker, list, id, toward_right) : ScreenResult{};
    case kit::ControlKind::slider: {
        const kit::Item* item = slider_item(list, id);
        if (!step || item == nullptr)
            return ScreenResult{};
        const int32_t stop = std::get<kit::SliderLook>(item->look).stop;
        return set_stop(picker, id, stop + (toward_right ? 1 : -1));
    }
    case kit::ControlKind::toggle:
        if (id == controls::every_seat)
            return use_everywhere(picker, step ? toward_right : !picker.every_seat);
        if (!option || option->spec.values.empty())
            return redrawn(!step);
        if (!step)
            return flip_toggle(picker, *option);
        return set_value(picker, option->spec, toward_right && option->spec.values.size() > 1);
    case kit::ControlKind::choice:
        if (step || !option)
            return ScreenResult{};
        return toggle_menu(state, *option);
    default:
        return std::nullopt;
    }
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
        return answer(PickerAction::cancel);
    leave_page(state);
    return redrawn();
}

} // namespace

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
        return redrawn(move_pointer(state, list, at, finger_reach));
    }
    if (button != 1)
        return {};
    if (kind == PointerKind::up) {
        if (release_hold(state))
            return redrawn();
        // A tap still has to activate. end_hold would clear the press, and
        // pointer_up would then see nothing held.
        state.hold = {};
        const kit::PointerOutcome released = kit::pointer_up(state.interaction, list, at);
        if (released.result == kit::PointerResult::activated)
            return activate(picker, state, list, released.control, released.at);
        return redrawn(finger || released.result != kit::PointerResult::none);
    }
    if (!inside_window(list, at) && state.menu == Menu::none && !holding(state))
        return {};
    const Press pressed = press(state, list, at, finger_reach, menu_field(picker, state));
    if (pressed.taken)
        return redrawn(pressed.redraw);
    const kit::Control* control = kit::control_of(list, pressed.outcome.control);
    if (control != nullptr && control->enabled && control->kind == kit::ControlKind::slider &&
        option_of(picker, control->id)) {
        hold_slider(state, control->id, at);
        return drag_slider(picker, list, control->id, pressed.outcome.at.x);
    }
    if (finger && !menu_item_control(pressed.outcome.control))
        hold_finger(state, list, at);
    if (const std::optional<std::string> row = row_id_of(picker, pressed.outcome.control);
        row && !finger)
        select_brain(picker, state, list, *row, false);
    return redrawn();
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
        if (const std::optional<ScreenResult> taken = menu_key(picker, state, pressed))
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
    const bool on_list = focus == controls::list;

    switch (pressed) {
    case kit::Key::escape:
        return go_back(state, list);
    case kit::Key::enter:
        if (on_list || focus == kit::no_control)
            return enter_list(picker, state, list);
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, focus, pressed)) {
            interaction.focus_shown = false;
            return *stepped;
        }
        break;
    case kit::Key::space:
    case kit::Key::left:
    case kit::Key::right:
        if (on_list && pressed == kit::Key::space)
            return {};
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, focus, pressed))
            return *stepped;
        break;
    case kit::Key::up:
    case kit::Key::down:
        if (on_list)
            return move_selection(picker, state, list, pressed);
        break;
    case kit::Key::home:
    case kit::Key::end:
    case kit::Key::page_up:
    case kit::Key::page_down:
        if (on_list)
            return move_selection(picker, state, list, pressed);
        if (details_focused(state, list))
            return redrawn(scroll_details(state, list, pressed));
        break;
    case kit::Key::yes:
    case kit::Key::no:
    case kit::Key::info:
    case kit::Key::backspace:
    case kit::Key::delete_forward:
        return {};
    case kit::Key::tab:
    case kit::Key::back_tab:
        break;
    }

    const kit::KeyOutcome outcome = kit::key(interaction, list, pressed);
    switch (outcome.result) {
    case kit::KeyResult::redraw:
        show_in_details(state, list, interaction.focused);
        return redrawn();
    case kit::KeyResult::to_control:
        if (const std::optional<ScreenResult> stepped =
                step_key(picker, state, list, outcome.control, pressed))
            return *stepped;
        return activate(picker, state, list, outcome.control, std::nullopt);
    case kit::KeyResult::accept:
        return enter_list(picker, state, list);
    case kit::KeyResult::none:
    case kit::KeyResult::scroll:
    case kit::KeyResult::cancel:
        break;
    }
    return {};
}

ScreenResult picker_wheel(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Point at, float notches
) {
    const int32_t items = state.menu == Menu::none ? 0 : menu_count(picker, state);
    return redrawn(turn_wheel(state, list, at, notches, items, details_step));
}

ScreenResult picker_command(
    Picker& /*picker*/, ScreenState& state, const kit::DisplayList& list, ScreenCommand command
) {
    if (command == ScreenCommand::use)
        return answer(PickerAction::use);
    if (holding(state)) {
        end_hold(state);
        return redrawn();
    }
    if (state.menu != Menu::none) {
        close_menu(state);
        return redrawn();
    }
    return go_back(state, list);
}

ScreenResult
picker_stick(Picker& /*picker*/, ScreenState& state, const kit::DisplayList& list, float notches) {
    return redrawn(turn_stick(state, list, notches, details_step));
}

} // namespace oa::ui::brain_picker
