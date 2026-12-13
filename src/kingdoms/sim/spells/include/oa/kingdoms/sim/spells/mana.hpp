// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana of the units the local player has selected.
#pragma once

#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::spells {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> mana_not_implemented = {};

/// Pointers to the units the local player has selected. The caller owns them.
///
/// The collector walks only the local seat's units, first to last, so the list
/// never holds more than that seat's unit window (`KingdomsGame.units_per_player`
/// is where placement stops). The caller's `capacity` is the store's bound; a
/// full store ends the program with `list full: selected units`.
struct SelectedList {
    /// Storage for the selected units, with room for `capacity` pointers.
    KingdomsUnit** units{};
    /// How many pointers `units` can hold.
    uint32_t capacity{};
    /// How many pointers are stored.
    uint32_t count{};
};

/// Collects the selection and changes its mana. An unset call ends the program
/// and names the call. It does not skip.
struct ManaHooks {
    void* context{};

    /// Appends each selected live unit of the local seat, in that seat's unit
    /// order, through append_selected_unit. The list is empty when this is
    /// called. Null ends the program.
    void (*collect)(void* context, SelectedList& selected){};

    /// Adds `amount` to the current mana. Called on the unit's mana: the
    /// current value followed by the maximum.
    ///
    /// The amount is added to the current mana. A sum strictly above the
    /// maximum becomes the maximum. An unordered compare keeps the sum. The
    /// maximum is not written. There is no result. Null ends the program.
    void (*add_mana)(void* context, KingdomsUnit& unit, float amount){};

    /// Spends `cost` from the current mana. Called on the unit's mana: the
    /// current value followed by the maximum.
    ///
    /// When `cost` is strictly greater than the current mana and the
    /// comparison is ordered, the current mana is left unchanged and the low
    /// byte of the result is 0. Otherwise the current mana becomes the current
    /// mana minus `cost`, and the low byte of the result is 1. An unordered
    /// comparison takes the spend. The maximum is not written. Null ends the
    /// program.
    uint8_t (*spend_mana)(void* context, KingdomsUnit& unit, float cost){};
};

/// Appends one selected unit.
///
/// A full store ends the program with `list full: selected units`.
///
/// @param[in,out] list selected units; count grows by one
/// @param unit unit to append
void append_selected_unit(SelectedList& list, KingdomsUnit* unit) noexcept;

/// Adds a large amount of mana to each selected unit and keeps it within the maximum.
///
/// Empties the list, collects the selected units, and asks for the add on
/// each one in that order. The amount is fixed. The list is released
/// afterwards, including when no unit was selected. The typed command line
/// is not read.
///
/// @param[in,out] selected storage for the selection; released before return
/// @param hooks collector and mana add; an unset call ends the program
void fill_selected_mana(SelectedList& selected, const ManaHooks& hooks) noexcept;

/// Spends each selected unit's current mana, which clears a finite current value.
///
/// Empties the list, collects the selected units, and spends each unit's
/// current mana from itself. The maximum is not written. The low byte of the
/// spend result is ignored. The list is released afterwards, including when
/// no unit was selected. The typed command line is not read.
///
/// @param[in,out] selected storage for the selection; released before return
/// @param hooks collector and mana spend; an unset call ends the program
void clear_selected_mana(SelectedList& selected, const ManaHooks& hooks) noexcept;

} // namespace oa::kingdoms::sim::spells
