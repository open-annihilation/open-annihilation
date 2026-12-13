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

/// Most units one pool can hold.
///
/// The pool count is stored in 16 bits, so a selection is at most this many
/// units. The caller provides the pointer store. A shorter store ends the
/// program when the selection does not fit.
inline constexpr uint32_t selected_unit_limit = 65535;

/// Pointers to the units the local player has selected. The caller owns them.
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

    /// Adds `amount` to the unit's current mana.
    ///
    /// The sum is formed at 80-bit precision as `amount` plus the current
    /// mana, then stored as a float. When that wider sum is strictly greater
    /// than the maximum and the comparison is ordered, the current mana is
    /// replaced with the bits of the maximum. An unordered sum, or a sum that
    /// is not greater, keeps the stored float. The maximum is not written.
    /// There is no result. Null ends the program.
    void (*add_mana)(void* context, KingdomsUnit& unit, float amount){};

    /// Spends `cost` from the unit's current mana.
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
/// The pool holds at most selected_unit_limit units, and the caller may have
/// given a shorter store. A full store ends the program and names the list.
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
