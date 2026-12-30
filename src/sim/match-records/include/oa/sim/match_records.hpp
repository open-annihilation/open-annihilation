// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Match changes and seat selection shared by simulation and networking.
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::match_records {

/// A feature event: an action byte and a map cell. `Type` is the type byte.
template <uint8_t Type>
struct FeatureEvent {
    static constexpr uint8_t type = Type;
    uint8_t action{};
    uint16_t x{};
    uint16_t y{};
};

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

/// The float 1/255 a full update's build byte is multiplied by.
inline constexpr float build_fraction_scale = 0.0039215689f;

/// What a full update does to a stored build fraction that is not a number.
enum class StoredNan {
    replaced, ///< the received fraction replaces it (Total Annihilation)
    kept      ///< the compare finds it equal, so it stays (Kingdoms)
};

/// Decodes a full update's build byte.
/// @param wire received byte
/// @return the byte times the float 1/255, rounded once to float
[[nodiscard]] inline float build_fraction(uint8_t wire) noexcept {
    return static_cast<float>(
        static_cast<double>(wire) * static_cast<double>(build_fraction_scale)
    );
}

/// Tells whether a received build byte changes the stored fraction. The
/// product is compared in double precision, so a byte whose product a float
/// cannot hold always differs, even from the fraction it stored before.
/// @param wire received byte
/// @param current the unit's build fraction
/// @param nan what a stored fraction that is not a number does
/// @return true when the receiver stores build_fraction(wire) and marks the unit
[[nodiscard]] inline bool
build_fraction_differs(uint8_t wire, float current, StoredNan nan) noexcept {
    const double product = static_cast<double>(wire) * static_cast<double>(build_fraction_scale);
    const auto stored = static_cast<double>(current);
    if (nan == StoredNan::kept)
        return product < stored || product > stored;
    return product != stored;
}

} // namespace oa::sim::match_records
