// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the battle rooms have in common: a player's row and the settings beside
// the rows. The skirmish room, the network room and the War Room's room show
// and change them here.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_skirmish {

/// What a battle room's row says of the seat it stands for.
struct SeatRow {
    std::string name{};              ///< the player, or the word for a row without one
    bool seated{};                   ///< a row without a player shows only its name
    std::string ping{};              ///< the way to the player and back, in milliseconds
    bool ready{};                    ///< whether the row's lamp is lit
    std::string_view side{};         ///< the side's name in the installed table; empty shows none
    std::string_view logo{};         ///< the start of the side's file names, such as "ara"
    std::optional<uint8_t> colour{}; ///< nothing until the host has given the player one
    uint8_t team{};                  ///< team index `0..3`, or `4` for no team
    std::string help{};              ///< the help line for the name; empty keeps the layout's
};

/// Finds a player's row.
///
/// A room's options stand in groups too, and one can have a row's name. Only a
/// player's row holds a name.
///
/// @param root the room's panel, its groups still nested
/// @param seat the seat's index, from 0
/// @return the row's group, or null when the panel has no such row
[[nodiscard]] formats::gui::Widget* seat_row(formats::gui::Widget& root, std::size_t seat);

/// Shows a seat in its row. The layout keeps its place.
///
/// @param[in,out] row the row's group
/// @param seat what the row says
void show_seat(formats::gui::Widget& row, const SeatRow& seat);

/// Where the unit limit's slider stands.
struct UnitSlider {
    int32_t range{};    ///< steps from one end to the other
    int32_t position{}; ///< steps from the lowest limit
};

/// Shows a room's settings: the check boxes the panel has and the unit limit's number.
///
/// Where the map's script runs, it decides the monarch, start and sight rules,
/// and their boxes are out of use. A box that is out of use in the panel stays so.
///
/// @param[in,out] root the room's panel, its groups still nested
/// @param rules the match settings
/// @param unit_ceiling the highest unit limit the room offers, or zero for the original room's
/// @param unit_floor the lowest unit limit the room offers
/// @param network whether the room is a network room, whose maps can have scripts
/// @return where the caller puts the unit limit's slider
[[nodiscard]] UnitSlider show_rules(
    formats::gui::Widget& root,
    const KingdomsMatchSettings& rules,
    int32_t unit_ceiling,
    int32_t unit_floor,
    bool network
);

/// Tells whether a setting's box is ticked. Map Revealed and Monarch
/// Expendable say the reverse of the setting they stand for.
///
/// @param rules the match settings
/// @param name the box's name in the screen file
/// @return empty when the name is no setting's box
[[nodiscard]] std::optional<bool>
rule_ticked(const KingdomsMatchSettings& rules, std::string_view name);

/// Changes the setting a check box stands for.
///
/// @param[in,out] rules the match settings
/// @param name the box's name in the screen file
/// @param ticked whether the box is ticked now
/// @return false when the box stands for no setting
bool change_rule(KingdomsMatchSettings& rules, std::string_view name, bool ticked);

/// Writes a room's settings in one line for the game's report: each box's name
/// and whether it is ticked, then the unit limit.
///
/// @param rules the match settings
/// @return the line, without an end
[[nodiscard]] std::string rules_line(const KingdomsMatchSettings& rules);

} // namespace oa::kingdoms::ui::screens_skirmish
