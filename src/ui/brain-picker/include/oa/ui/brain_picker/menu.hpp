// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A computer seat's menu. Each room supplies its own drawing and placement.
#pragma once

#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/input.hpp"

namespace oa::ui::brain_picker {

/// What one row of a seat's brain menu is.
enum class BrainMenuKind : uint8_t {
    heading,    ///< the menu's title
    built_in,   ///< the built-in computer player
    brain,      ///< an installed brain
    options,    ///< "Options...", which opens the brain picker on the seat's options
    every_seat, ///< "Use for every computer seat", a check box
    get_brains, ///< "Get more brains…", which opens the Library at Brains
};

/// One row of a seat's brain menu.
struct BrainMenuRow {
    BrainMenuKind kind{};                    ///< what the row is
    std::string id{};                        ///< the brain's id; empty for every other row
    std::string words{};                     ///< the row's words, in UTF-8
    std::string level_id{};                  ///< the level the row plays at; empty for none
    std::string level_words{};               ///< that level's name, in UTF-8
    std::vector<std::string> level_ids{};    ///< the brain's levels, in its order
    std::vector<std::string> level_names{};  ///< their names, in UTF-8
    bool current{};                          ///< the seat plays it now
    bool unfit{};                            ///< it cannot play this game, and cannot be chosen
    oa::ui::brain_picker::SeatShown shown{}; ///< what its card reads
};

/// A seat's brain menu while it is open.
struct BrainMenu {
    int32_t seat{-1};                 ///< the seat it is open on; -1 while it is closed
    std::vector<BrainMenuRow> rows{}; ///< its rows, top to bottom
    int32_t selected{-1};             ///< the row the pointer or the keys are on; -1 for none
    bool every{};                     ///< "Use for every computer seat" is ticked
    /// The seat's options, kept while it keeps its brain.
    std::vector<std::pair<std::string, std::string>> options{};
    kit::artless::SourceRect rect{}; ///< the list box, in frame pixels
};

/// What a press or a key on the menu asks for.
struct BrainMenuAnswer {
    /// What to do.
    enum class Kind : uint8_t {
        none,       ///< nothing; the menu takes the input
        close,      ///< close the menu
        choose,     ///< write `choice` and close
        level,      ///< write `choice` and keep the menu open
        every,      ///< write `choice` onto every computer seat and keep the menu open
        options,    ///< close and open the brain picker on the seat's choice and its options
        get_brains, ///< close and open the Library at Brains
    } kind{};
    oa::ui::brain_picker::Choice choice{}; ///< the choice to write
    bool every{};                          ///< write it onto every computer seat
};

/// Words of the brain menu.
namespace brain_menu_words {
/// The menu's title over a seat.
inline constexpr std::string_view seat_heading = "Computer player for this seat";
/// The menu's title on the new-campaign screen.
inline constexpr std::string_view campaign_heading = "Computer player in the missions";
/// The check box that writes the seat's brain onto every computer seat.
inline constexpr std::string_view every_seat = "Use for every computer seat";
/// The row that opens the Library at Brains.
inline constexpr std::string_view get_brains = "Get more brains...";
/// The row that opens the brain picker on the seat's brain and its options.
inline constexpr std::string_view options = "Options...";
} // namespace brain_menu_words

/// Adds the actions offered under a seat's brains and selects its current row.
void finish_brain_menu(
    BrainMenu& menu, const library::TextHooks& text, bool options, bool every, bool library_row
);

/// Lists the choices of the picker, with arrows on the seat's current level.
[[nodiscard]] BrainMenu seat_menu(const Picker& picker, bool library_row);

/// Names a row and gives its value to the room's controls.
[[nodiscard]] kit::Control menu_control(const BrainMenu& menu, const BrainMenuRow& row);

/// Tells whether a menu row can be chosen.
///
/// @param row the row
/// @return true for the built-in player, a brain that fits, the check box and the Library row
[[nodiscard]] bool choosable(const BrainMenuRow& row) noexcept;

/// Steps the current row's level one way, round its levels.
///
/// @param menu the menu
/// @param row the row
/// @param forward true for the level after
/// @return a level answer; none for a row without levels to step through
[[nodiscard]] BrainMenuAnswer
step_level(const BrainMenu& menu, const BrainMenuRow& row, bool forward);

/// Answers a press on one row.
///
/// @param[in,out] menu the menu; the check box turns
/// @param index the row
/// @return what to do
[[nodiscard]] BrainMenuAnswer press_row(BrainMenu& menu, int32_t index);

/// Answers a key: Up and Down move the selection over the rows that can be
/// chosen, Left and Right step the current row's level on its row, Return
/// and Space press the selected row, Escape closes.
///
/// @param[in,out] menu the menu
/// @param pressed the key
/// @return what to do; none for a key the menu does not use, which it takes all the same
[[nodiscard]] BrainMenuAnswer brain_menu_key(BrainMenu& menu, oa::ui::kit::Key pressed);

} // namespace oa::ui::brain_picker
