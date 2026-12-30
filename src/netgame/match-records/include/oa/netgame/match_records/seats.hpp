// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Seat lookups over a caller-supplied player record. The record's fields, the
// seat count and the status bytes are the caller's: this header names none of
// a game's own.
#include "oa/sim/match_records.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace oa::netgame::match_records {

using oa::sim::match_records::first_machine_player_id;
using oa::sim::match_records::host_seat_index;
using oa::sim::match_records::seat_id;
using oa::sim::match_records::SeatRules;
using oa::sim::match_records::simulated_here;

/// Finds the lowest seat that answers to an id.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seats The match's seats, in slot order.
/// @param id Transport id. `rules.absent_id` never matches.
/// @param rules Status bytes and the absent id.
/// @return The slot, or `seats.size()` when no seat answers to `id`.
template <class Seat, class Access>
[[nodiscard]] std::size_t
seat_index_of(std::span<const Seat> seats, uint32_t id, SeatRules rules) noexcept {
    if (id == rules.absent_id)
        return seats.size();
    for (std::size_t slot = 0; slot != seats.size(); ++slot)
        if (seat_id<Seat, Access>(seats, slot, rules) == id)
            return slot;
    return seats.size();
}

/// Finds the seat that answers to an id.
///
/// @tparam Seat Player record, const or not.
/// @tparam Access Reads the record.
/// @param seats The match's seats, in slot order.
/// @param id Transport id. `rules.absent_id` never matches.
/// @param rules Status bytes and the absent id.
/// @return The seat, or null when no seat answers to `id`.
template <class Seat, class Access>
[[nodiscard]] Seat* seat_of_id(std::span<Seat> seats, uint32_t id, SeatRules rules) noexcept {
    using Record = std::remove_const_t<Seat>;
    const auto index = seat_index_of<Record, Access>(
        std::span<const Record>(seats.data(), seats.size()), id, rules
    );
    return index >= seats.size() ? nullptr : &seats[index];
}

/// Returns the id of the first seat with one status.
///
/// The seat's occupied flag is not read. A free status is not special here:
/// the caller names the status it wants.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seats The match's seats, in slot order.
/// @param status Status byte to find.
/// @param rules Supplies the absent id.
/// @return That seat's id, or `rules.absent_id` when no seat has `status`.
template <class Seat, class Access>
[[nodiscard]] uint32_t
first_id_with_status(std::span<const Seat> seats, uint8_t status, SeatRules rules) noexcept {
    for (const Seat& seat : seats)
        if (Access::status(seat) == status)
            return Access::id(seat);
    return rules.absent_id;
}

/// Finds the first seat a joining player takes.
///
/// A seat is free when it is not occupied and its status is not closed.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seats The match's seats, in slot order.
/// @param rules The closed status.
/// @return The slot, or `seats.size()` when every seat is occupied or closed.
template <class Seat, class Access>
[[nodiscard]] std::size_t free_seat_index(std::span<const Seat> seats, SeatRules rules) noexcept {
    for (std::size_t slot = 0; slot != seats.size(); ++slot) {
        const Seat& seat = seats[slot];
        if (Access::in_use(seat) == 0 && Access::status(seat) != rules.status_closed)
            return slot;
    }
    return seats.size();
}

/// The occupied seat with the highest id whose status is one of two values.
///
/// Occupied is `Access::in_use`, as in `host_seat_index`. Equal ids keep the
/// earlier seat. The caller applies the host mark; this returns only a slot.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seats The match's seats, in slot order.
/// @param status_a First status that can hold the mark.
/// @param status_b Second status that can hold the mark.
/// @return That slot, or `seats.size()` when no occupied seat has either status.
template <class Seat, class Access>
[[nodiscard]] std::size_t
highest_id_seat_index(std::span<const Seat> seats, uint8_t status_a, uint8_t status_b) noexcept {
    std::size_t chosen = seats.size();
    uint32_t highest = 0;
    bool found = false;
    for (std::size_t slot = 0; slot != seats.size(); ++slot) {
        const Seat& seat = seats[slot];
        if (Access::in_use(seat) == 0)
            continue;
        const uint8_t status = Access::status(seat);
        if (status != status_a && status != status_b)
            continue;
        const uint32_t id = Access::id(seat);
        if (!found || highest < id) {
            found = true;
            highest = id;
            chosen = slot;
        }
    }
    return chosen;
}

/// Finds the lowest unused machine number in a room.
///
/// @param seats the playing slots, excluding any spare record
/// @param limit highest machine number
/// @param group_of reads the machine number, or zero for inactive seats
/// @return the available number or zero if all are taken
template <class Seats, class Group>
[[nodiscard]] uint32_t
free_machine_group(const Seats& seats, uint32_t limit, Group group_of) noexcept {
    for (uint32_t group = 1; group <= limit; ++group) {
        bool held = false;
        for (const auto& player : seats)
            held = held || group_of(player) == group;
        if (!held)
            return group;
    }
    return 0;
}

/// Checks whether two active seats play on one machine.
///
/// @tparam Limit highest machine number
/// @param seats the playing slots, excluding any spare record
/// @param group_of reads the machine number, or zero for inactive seats
/// @return true for a repeated group within the room's range
template <uint32_t Limit, class Seats, class Group>
[[nodiscard]] bool shared_machine(const Seats& seats, Group group_of) noexcept {
    std::array<bool, Limit + 1> taken{};
    for (const auto& player : seats) {
        const auto group = group_of(player);
        if (group == 0 || group > Limit)
            continue;
        if (taken[group])
            return true;
        taken[group] = true;
    }
    return false;
}

/// Result when every colour is held by another player.
enum class FullPalette { first_choice, after_last };

/// Searches a player's palette once, wrapping at its end.
///
/// @param preferred requested colour, with out-of-range requests starting at zero
/// @param count number of colours in the room
/// @param full rule for an exhausted palette
/// @param available tests whether the player may take a given colour
/// @return the first available colour, or the game's fallback
template <class Available>
[[nodiscard]] uint32_t
choose_colour(uint32_t preferred, uint32_t count, FullPalette full, Available available) noexcept {
    const uint32_t first = preferred < count ? preferred : 0;
    auto candidate = first;
    for (uint32_t tried = 0; tried < count; ++tried) {
        if (candidate >= count)
            candidate = 0;
        if (available(candidate))
            return candidate;
        ++candidate;
    }
    return full == FullPalette::first_choice ? first : candidate;
}

} // namespace oa::netgame::match_records
