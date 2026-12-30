// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain seat picker's screen, built only from the UI kit's components:
// a modal window at the size class's dialog size, the list of brains, the
// selected brain's details, and the footer. The pointer, a finger, the keys,
// the wheel and the controller drive the model and the screen state. Nothing
// here hosts the screen. A host lays it out for its frame, draws it, passes
// its input in and acts on what the input returns. Every player word is
// looked up in the interface catalogue. Which rows show, their order, their
// lines and what is locked come from the model.
#pragma once

#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/picker_screen/state.hpp"
#include "oa/ui/picker_screen/window.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::ui::brain_picker {

// The window's size, its rows' heights, its badges, its drawing and what a
// screen keeps of the pointer, the panes and the drop-down are the ones both
// pickers have.
using picker_screen::compact_row_height;
using picker_screen::details_badge_side;
using picker_screen::draw_picker;
using picker_screen::large_row_height;
using picker_screen::Menu;
using picker_screen::PointerKind;
using picker_screen::regular_row_height;
using picker_screen::row_badge_side;
using picker_screen::ScreenState;
using picker_screen::window_size;

/// The picker's name on the OA layer. Its controls' dialog is oa. and it.
inline constexpr std::string_view screen_name = "brain-picker";

// The controls' automation names, which journeys press as oa. and the name.

/// The list. Its rows are brains.row.<id>, and the built-in player's is
/// brains.row.built-in. Kind list.
inline constexpr std::string_view name_list = "brains.list";
/// What a row's name starts with. The brain's id, as a name word, follows.
/// The built-in player's name is brains.row.built-in. Kind list_item. Its
/// text is the name.
inline constexpr std::string_view name_row_prefix = "brains.row.";
/// The level strip. Its parts are the level ids, in the brain's order.
inline constexpr std::string_view name_level = "brains.level";
/// What an option control's name starts with. The option's id, as a name
/// word, follows.
inline constexpr std::string_view name_option_prefix = "brains.option.";
/// "Use for every computer seat". A toggle, parts off and on.
inline constexpr std::string_view name_every_seat = "brains.every-seat";
/// Compact's DETAILS.
inline constexpr std::string_view name_details = "brains.details";
/// The details page's BACK.
inline constexpr std::string_view name_back = "brains.back";
/// CANCEL.
inline constexpr std::string_view name_cancel = "brains.cancel";
/// USE THIS.
inline constexpr std::string_view name_use = "brains.use";
/// The header's close mark.
inline constexpr std::string_view name_close = "brains.close";
/// The hint under the header. Kind area: it takes no press, and its text is
/// the words shown.
inline constexpr std::string_view name_hint = "brains.hint";
/// The footer's summary. Kind area, as the hint is.
inline constexpr std::string_view name_summary = "brains.summary";
/// The details' name. Kind area, so a text-only details pane still has a
/// clip the scroll can read. It takes no press and no focus.
inline constexpr std::string_view name_brain = "brains.name";
/// The list's scroll bar. It takes no focus.
inline constexpr std::string_view name_list_bar = "brains.list.bar";
/// The details' scroll bar. It takes no focus.
inline constexpr std::string_view name_details_bar = "brains.details.bar";

/// The list pane's width at Regular, in points.
inline constexpr int32_t regular_list_width = 300;
/// The list pane's width at Large, in points.
inline constexpr int32_t large_list_width = 360;
/// What one input asked of the host.
enum class PickerAction : uint8_t {
    none,   ///< the screen did it itself
    cancel, ///< close the picker
    use,    ///< use the choice
};

/// What the host does after one input.
struct ScreenResult {
    PickerAction action{PickerAction::none}; ///< what the host is to do
    bool redraw{};                           ///< lay the screen out and draw it again
};

/// The picker's own keys and controller buttons, beyond the kit's keys. A
/// host maps the platform's keys and buttons to these. The controller's
/// D-pad and left stick are the kit's arrows, its A is Space, and its right
/// stick is picker_stick.
enum class ScreenCommand : uint8_t {
    back, ///< the controller's B: close a menu, else leave the details page, else close
    use,  ///< the controller's Menu: use the choice
};

/// Lays the picker out for a frame.
///
/// The window, from its top left corner: the header titled "Computer player"
/// with the seat and the mod at its right, and a close mark; the hint, when
/// the model gives one; the list, the built-in player first, each row with a
/// badge, a name, one line, the Full awareness chip at Regular and Large, and
/// the check mark on the chosen row; the selected brain's details beside the
/// list at Regular and Large; and the footer. At Compact the details are a
/// page of their own: while details_page is set this returns what
/// details_page_layout returns. Every control is named (the names above).
/// Tab's order is the list, the level strip, the option controls, the
/// every-seat switch, CANCEL, USE THIS and the close mark. At Compact it is
/// the list, DETAILS, CANCEL, USE THIS and the close mark. The list is one
/// stop. The screen has no filter controls. The labels take
/// no focus, and neither does a scroll bar.
///
/// @param picker the picker
/// @param state the screen's state
/// @param frame the frame the layer gives
/// @param fonts the fonts the texts are measured in
/// @return the display list, in the window's points
[[nodiscard]] kit::DisplayList picker_layout(
    const Picker& picker, const ScreenState& state, const kit::Frame& frame, const kit::Fonts& fonts
);

/// Lays out Compact's details page: the header, the selected brain's
/// details, and BACK and USE THIS.
///
/// picker_layout calls this while details_page is set at Compact. Tab's
/// order is the level strip, the option controls, the every-seat switch,
/// BACK, USE THIS and the close mark.
///
/// @param picker the picker
/// @param state the screen's state
/// @param frame the frame the layer gives
/// @param fonts the fonts the texts are measured in
/// @return the display list, in the window's points
[[nodiscard]] kit::DisplayList details_page_layout(
    const Picker& picker, const ScreenState& state, const kit::Frame& frame, const kit::Fonts& fonts
);

/// Takes a pointer's move, press or release, in the window's points.
///
/// A press on a row selects it, through select. A press on the level strip,
/// an option control or the every-seat switch changes that control: a
/// slider's knob is held and dragged, and a drop-down is opened and an item
/// chosen. DETAILS, BACK, CANCEL, USE THIS and the header's × do what they
/// say. A finger that moves past its reach in the list or the details scrolls
/// that pane and presses nothing on lift. A tap selects. A press outside an
/// open drop-down only closes it. Scroll bars are held as the Library's are.
///
/// @param[in,out] picker the model
/// @param[in,out] state the screen's state
/// @param list the display list the screen shows now
/// @param kind a move, a press or a release
/// @param button the pointer's button, 1 for the left; 0 for a move
/// @param at the pointer, in the window's points; it may lie outside the window
/// @param finger_reach how far a finger's press may lie from a control, in
///     points; 0 for a mouse
/// @return what the host is to do
ScreenResult picker_pointer(
    Picker& picker,
    ScreenState& state,
    const kit::DisplayList& list,
    PointerKind kind,
    uint8_t button,
    kit::Point at,
    int32_t finger_reach
);

/// Takes a key, as the kit names it.
///
/// Tab and Shift+Tab follow the declared order, and a details control that
/// is clipped out of view is scrolled into view so the keys can reach it.
/// The arrows move by where controls sit. On the list, Up and Down move the
/// selection and keep the focus, staying on the list at its ends. Page Up
/// and Page Down move by the rows shown, and Home and End go to its ends.
/// Left and Right step a level strip, a choice strip or a slider. Space flips
/// the every-seat switch or a toggle. Enter opens Compact's details page, or
/// moves the focus to the details' first control at Regular and Large, and
/// on USE THIS answers use. Escape closes an open drop-down, else leaves the
/// details page, else answers cancel. An open drop-down takes the arrows,
/// Home, End, Page Up, Page Down, Enter, Space and Escape first.
///
/// @param[in,out] picker the model
/// @param[in,out] state the screen's state
/// @param list the display list the screen shows now
/// @param pressed the key
/// @return what the host is to do
ScreenResult
picker_key(Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Key pressed);

/// Takes a turn of the wheel: it scrolls the pane under the pointer, or the
/// open drop-down's items.
///
/// @param[in,out] picker the model
/// @param[in,out] state the screen's state
/// @param list the display list the screen shows now
/// @param at the pointer, in the window's points
/// @param notches the turn; positive away from the player, towards the top
/// @return what the host is to do
ScreenResult picker_wheel(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, kit::Point at, float notches
);

/// Takes one of the picker's own keys or controller buttons.
///
/// `back` does what Escape does. `use` answers use.
///
/// @param[in,out] picker the model
/// @param[in,out] state the screen's state
/// @param list the display list the screen shows now
/// @param command what was pressed
/// @return what the host is to do
ScreenResult picker_command(
    Picker& picker, ScreenState& state, const kit::DisplayList& list, ScreenCommand command
);

/// Takes the controller's right stick: it scrolls the pane that holds the
/// focus, the details while the focus is on one of their controls, and the
/// list otherwise.
///
/// @param[in,out] picker the model
/// @param[in,out] state the screen's state
/// @param list the display list the screen shows now
/// @param notches the stick's turn, as notches of the wheel; positive towards the top
/// @return what the host is to do
ScreenResult
picker_stick(Picker& picker, ScreenState& state, const kit::DisplayList& list, float notches);

} // namespace oa::ui::brain_picker
