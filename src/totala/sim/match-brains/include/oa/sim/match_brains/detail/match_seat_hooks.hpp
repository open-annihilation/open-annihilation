// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's answers for the brain in one seat of a match.
#pragma once

#include "oa/sim/brains/seat_hooks.hpp"

namespace oa::sim::brains {

struct Seat;
/// Sends the seat’s chat or records a shadow refusal.
uint8_t match_say(void*, std::string_view, uint8_t, uint8_t);
/// Binds order and weapon queries on unit handles.
void bind_match_handles(SeatHooks& hooks) noexcept;
/// Sets the builder lists and the computer player's strength table.
void bind_match_profile(SeatHooks& hooks, const Seat& seat) noexcept;
/// Binds live definition fields and weapon damage.
void bind_match_definitions(SeatHooks& hooks) noexcept;
/// Binds the sites methods of a world or a match.
void bind_match_sites(SeatHooks& hooks) noexcept;
/// Binds the unit sets methods of a world or a match.
void bind_match_unit_sets(SeatHooks& hooks) noexcept;
/// Binds the grids methods of a world or a match.
void bind_match_grids(SeatHooks& hooks) noexcept;
/// Binds the map methods of a world or a match.
void bind_match_map(SeatHooks& hooks) noexcept;

/// Sets the order checks and writes for a match or a bare world.
///
/// @param hooks the seat's calls
void bind_match_orders(SeatHooks& hooks) noexcept;

/// The table of a seat that plays in a match.
///
/// @param seat the seat, whose `match` is set; it outlives the table
/// @return the table
[[nodiscard]] SeatHooks match_seat_hooks(Seat& seat) noexcept;

/// The table of a seat that reads a bare world: units and players as in a
/// match, and no generations, contacts, settlements or build lists of a match.
///
/// @param seat the seat, whose `calls.host.world` is set; it outlives the table
/// @return the table
[[nodiscard]] SeatHooks world_seat_hooks(Seat& seat) noexcept;

} // namespace oa::sim::brains
