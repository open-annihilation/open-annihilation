// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The gamepad on the Kingdoms menus. The buttons mean what they mean on Total
// Annihilation's menus (the shared pad controls' menus layer): the D-pad and
// the bumpers move the focus, A presses the focused control (with none, it
// focuses the first), B goes back as Escape does and Start presses the
// default button as Enter does. The focus walks the controls of the screen
// that takes input, in the order its screen file lists them, which is the
// order Tab walks a Kingdoms dialog.

#include "oa/formats/gui.hpp"
#include "oa/ui/pad_controls.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::kingdoms::app::pad_menus {

/// One control the focus can rest on, in menu pixels.
struct Stop {
    std::string name{};                                  ///< the control's name in its screen file
    int32_t x{};                                         ///< left
    int32_t y{};                                         ///< top
    int32_t width{};                                     ///< width
    int32_t height{};                                    ///< height
    formats::gui::Kind kind{formats::gui::Kind::button}; ///< what the control is
};

/// What a gamepad button does on a menu.
enum class Move : uint8_t {
    none,           ///< nothing: the button keeps any meaning the screen gives it
    up,             ///< D-pad up: the previous control, or a list's previous row
    down,           ///< D-pad down: the next control, or a list's next row
    left,           ///< D-pad left: the previous control, or a slider one step down
    right,          ///< D-pad right: the next control, or a slider one step up
    previous,       ///< L1: the previous control
    next,           ///< R1: the next control
    press,          ///< A: the focused control; with none, the focus moves to the first
    back,           ///< B: Escape
    default_button, ///< Start: Enter
};

/// Resolves a physical button in the shared menus map.
///
/// @param sdl_button SDL's number for the button
/// @param context the active controller settings, including handedness
/// @return the menu action, or none for an unknown button
[[nodiscard]] oa::ui::pad_controls::Action
action_of(int32_t sdl_button, const oa::ui::pad_controls::MapContext& context) noexcept;

/// Reads a gamepad button through the shared menus map.
///
/// @param sdl_button SDL's number for the button
/// @return what it does on a menu
[[nodiscard]] Move move_of(int32_t sdl_button) noexcept;

/// Appends a panel's controls that can take the focus, in the panel's order:
/// buttons, check boxes, radio and stage buttons, scroll buttons, sliders,
/// lists and edit lines that have area. Labels of one name, each under the
/// last at the same column and size, are the rows of a list the screen fills,
/// and are one stop of kind list_box covering them all.
///
/// @param panel the panel; its children are read, not their children
/// @param[in,out] stops the list
void add_stops(const formats::gui::Widget& panel, std::vector<Stop>& stops);

/// The control the focus moves to, wrapping at either end.
///
/// @param stops the screen's controls
/// @param focused the focused control, matched by name and place; none, or a
///     control not among the stops, starts from the first control (forwards)
///     or the last
/// @param backwards true for the previous control
/// @return the index of the stop, or none when there are no stops
[[nodiscard]] std::optional<std::size_t>
step(std::span<const Stop> stops, const std::optional<Stop>& focused, bool backwards) noexcept;

} // namespace oa::kingdoms::app::pad_menus
