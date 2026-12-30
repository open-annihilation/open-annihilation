// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a picker's screen keeps between layouts, and the numbers of the
// controls both pickers have.
#pragma once

#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"

#include <cstdint>
#include <string>

namespace oa::ui::picker_screen {

/// Which drop-down is open. One menu is open at a time. The brain picker
/// opens only an option's.
enum class Menu : uint8_t {
    none,   ///< no menu
    filter, ///< Compact's filter drop-down
    tags,   ///< TAGS
    choice, ///< one option's drop-down; menu_option names it
};

/// What a pointer did, as the OA layer passes it to a screen.
enum class PointerKind : uint8_t {
    move, ///< it moved
    down, ///< a button or a finger pressed
    up,   ///< a button or a finger let go
};

/// What the picker's screen keeps between layouts, beside the model.
struct ScreenState {
    kit::Interaction interaction{};  ///< the hover, the press and the focus
    int32_t list_scroll{};           ///< how far the list is scrolled, in points
    int32_t details_scroll{};        ///< how far the details are scrolled, in points
    kit::WheelCarry list_wheel{};    ///< the wheel's turn the list has not scrolled yet
    kit::WheelCarry details_wheel{}; ///< the wheel's turn the details have not scrolled yet
    Menu menu{Menu::none};           ///< which drop-down is open
    std::string menu_option{};       ///< the option, when menu is choice
    int32_t menu_first{};            ///< the first item the open menu shows
    int32_t menu_marked{-1};         ///< the item the pointer or the keys mark; -1 is none
    /// Compact shows the selected row's details on their own page.
    bool details_page{false};
    /// Which scroll bar a press holds.
    enum class Bar : uint8_t {
        none,    ///< none
        list,    ///< the list's
        details, ///< the details'
    };
    Bar bar{Bar::none}; ///< the held scroll bar
    int32_t bar_grab{}; ///< where on the thumb the pointer took hold, from its top

    /// A press that is not the scroll bar: a grip, a finger in a pane, or a
    /// slider's knob. Empty of kind while nothing is held.
    struct PointerHold {
        /// What the press is becoming.
        enum class Kind : uint8_t {
            none,   ///< nothing held
            grip,   ///< a row's drag handle, in the mutator picker
            finger, ///< a finger in the list or the details, which may scroll
            slider, ///< a number option's knob
        };
        Kind kind{Kind::none}; ///< what is held
        kit::Point from{};     ///< where it pressed, in window points
        int32_t offset{};      ///< how far the pane was scrolled when it pressed
        bool scrolling{};      ///< the finger moved past its reach and presses nothing
        bool in_details{};     ///< the finger pressed in the details, not the list
        kit::ControlId control{kit::no_control}; ///< the slider or the grip
        int32_t grab{}; ///< where on the dragged row the pointer took hold, from its top
    };

    PointerHold hold{}; ///< the press, beside a held scroll bar
};

/// The numbers of the controls both pickers have. A picker numbers its own
/// from `first_own`, and its rows' parts between the bands here.
namespace controls {

inline constexpr kit::ControlId list = 1;          ///< the list
inline constexpr kit::ControlId details = 2;       ///< Compact's DETAILS
inline constexpr kit::ControlId back = 3;          ///< the details page's BACK
inline constexpr kit::ControlId cancel = 4;        ///< CANCEL
inline constexpr kit::ControlId use = 5;           ///< the button that uses the choice
inline constexpr kit::ControlId close_mark = 6;    ///< the header's close mark
inline constexpr kit::ControlId hint_label = 7;    ///< the hint label
inline constexpr kit::ControlId summary_label = 8; ///< the summary label
inline constexpr kit::ControlId list_bar = 9;      ///< the list's scroll bar
inline constexpr kit::ControlId details_bar = 10;  ///< the details' scroll bar
inline constexpr kit::ControlId first_own = 20;    ///< the first number a picker gives itself

/// The first row. The row at place p is first_row + p.
inline constexpr kit::ControlId first_row = 1000;
/// The number after the last row's.
inline constexpr kit::ControlId after_rows = 2000;
/// The first option control of the selected row.
inline constexpr kit::ControlId first_option = 4000;
/// The number after the last option's.
inline constexpr kit::ControlId after_options = 5000;
/// The first item of the open menu.
inline constexpr kit::ControlId first_menu_item = 6000;

inline constexpr int32_t list_group = 0;    ///< the list's scroll group
inline constexpr int32_t details_group = 1; ///< the details' scroll group

} // namespace controls
} // namespace oa::ui::picker_screen
