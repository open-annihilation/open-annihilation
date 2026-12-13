// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Seat lookups over a caller-supplied player record. The record's fields, the
// seat count and the status bytes are the caller's: this header names none of
// a game's own.

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace oa::netgame::match_records {

/// Status bytes and the id that names no seat. The caller fills every field.
struct SeatRules {
    uint8_t status_free{};     ///< a seat that answers to no id
    uint8_t status_local{};    ///< a human on this machine
    uint8_t status_computer{}; ///< a computer player on this machine
    uint8_t status_closed{};   ///< a seat a joining player does not take
    uint32_t absent_id{};      ///< returned when no seat matches; never itself a match
};

/// Returns the transport id a seat answers to.
///
/// `Access` has `id`, `status` and `in_use`, each a static function of one
/// const seat. `in_use` is zero when the seat is not occupied.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seats The match's seats, in slot order. The count is `seats.size()`.
/// @param slot Slot to read.
/// @param rules Status bytes and the absent id.
/// @return The seat's id, or `rules.absent_id` when `slot` is past the seats or the seat is free.
template <class Seat, class Access>
[[nodiscard]] uint32_t
seat_id(std::span<const Seat> seats, std::size_t slot, SeatRules rules) noexcept {
    if (slot >= seats.size() || Access::status(seats[slot]) == rules.status_free)
        return rules.absent_id;
    return Access::id(seats[slot]);
}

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

/// Tells whether this machine simulates the seat.
///
/// True when the seat is occupied and its status is the human status or the
/// computer status. Occupied means `in_use` is not zero.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seat One seat.
/// @param rules Status bytes.
/// @return True when this machine simulates `seat`.
template <class Seat, class Access>
[[nodiscard]] bool simulated_here(const Seat& seat, SeatRules rules) noexcept {
    if (Access::in_use(seat) == 0)
        return false;
    const auto status = Access::status(seat);
    return status == rules.status_local || status == rules.status_computer;
}

/// Returns the id of the first occupied seat this machine simulates.
///
/// @tparam Seat Player record.
/// @tparam Access Reads `Seat`.
/// @param seats The match's seats, in slot order.
/// @param rules Status bytes and the absent id.
/// @return That seat's id, or `rules.absent_id` when this machine simulates none.
template <class Seat, class Access>
[[nodiscard]] uint32_t
first_machine_player_id(std::span<const Seat> seats, SeatRules rules) noexcept {
    for (const Seat& seat : seats)
        if (simulated_here<Seat, Access>(seat, rules))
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

/// Finds the first seat whose setup block carries the caller's host mark.
///
/// Whether a seat is occupied is `SeatAccess::in_use`, not a rule of this
/// module. An access that answers occupied for every seat counts a seat
/// whose own occupied word is clear. The mark matches when
/// `(InfoAccess::mark(*info) & host_mask)` is not zero, so `host_mask` is
/// the caller's: one bit, or the whole mark byte when the mask is 0xff.
///
/// @tparam Seat Player record.
/// @tparam SeatAccess Reads whether the seat is occupied.
/// @tparam InfoAccess Reads the mark byte from the setup block `info_of` returns.
/// @tparam InfoOf Callable, `const Info*(const Seat&)`. Null means the seat has no setup block.
/// @param seats The match's seats, in slot order.
/// @param host_mask Bits that mark the host inside the setup block's mark byte.
/// @param info_of Resolves a seat to its setup block.
/// @return The slot, or `seats.size()` when no seat the access calls occupied carries the mark.
template <class Seat, class SeatAccess, class InfoAccess, class InfoOf>
[[nodiscard]] std::size_t
host_seat_index(std::span<const Seat> seats, uint8_t host_mask, InfoOf info_of) noexcept {
    for (std::size_t slot = 0; slot != seats.size(); ++slot) {
        const Seat& seat = seats[slot];
        if (SeatAccess::in_use(seat) == 0)
            continue;
        const auto* info = info_of(seat);
        if (info != nullptr && (InfoAccess::mark(*info) & host_mask) != 0)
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

} // namespace oa::netgame::match_records
