// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <optional>

namespace oa::sim::unit_slots_shared {

/// One seat's inclusive range of unit slots in a pool.
///
/// Slot 0 is the spare outside every window. Window `rank` starts at
/// `rank * per_player + 1` and ends `per_player - 1` slots later.
struct SlotWindow {
    int64_t first{};
    int64_t last{};
};

/// Window of one seat in a pool laid out in seat order.
///
/// @param per_player slots in one window
/// @param rank position of the seat in the layout order
/// @return the window's first and last slot indexes
[[nodiscard]] constexpr SlotWindow slot_window(int64_t per_player, int64_t rank) noexcept {
    const int64_t first = rank * per_player + 1;
    return {first, first + per_player - 1};
}

/// One seat's order key: its id and its place among the seats.
struct SeatKey {
    uint32_t id{};
    int64_t seat{};
};

/// Whether `left` seats before `right`.
///
/// By id, the smaller id comes first, compared unsigned. Otherwise the
/// seat that sits earlier comes first. Equal keys are not before each
/// other, so an order built on this keeps equal seats in seat order.
///
/// @param left seat on the left
/// @param right seat on the right
/// @param by_id true to order by id, false to order by seat
/// @return true when `left` comes first
[[nodiscard]] constexpr bool seat_before(SeatKey left, SeatKey right, bool by_id) noexcept {
    return by_id ? left.id < right.id : left.seat < right.seat;
}

/// Orders seats in place by the `before` test.
///
/// An element that belongs before the first seat is shifted all the way
/// to the front. Any other element walks back while it still belongs
/// before the previous seat. The compare looks two seats back because
/// the shift has not moved the cursor yet. Equal seats keep their order.
///
/// @param first first seat
/// @param last one past the last seat
/// @param before true when its first seat comes before its second
template <class T, class Before>
void order_seats(T* first, T* last, Before before) {
    if (first == last)
        return;
    for (T* cursor = first + 1; cursor != last; ++cursor) {
        const T value = *cursor;
        T* place = cursor;
        if (!before(value, *first)) {
            bool less = before(value, *(cursor - 1));
            while (less) {
                *place = *(place - 1);
                less = before(value, *(place - 2));
                --place;
            }
            *place = value;
        } else {
            while (place != first) {
                *place = *(place - 1);
                --place;
            }
            *first = value;
        }
    }
}

/// Counts the slots in a window that the caller's test accepts.
///
/// Each game supplies its own test: what a slot holds, and whether it
/// counts, is the game's own rule.
///
/// @param first first slot of the window
/// @param last last slot of the window
/// @param matches true when a slot counts
/// @return how many slots in the window match
template <class Matches>
[[nodiscard]] uint32_t count_matching(uint32_t first, uint32_t last, Matches matches) noexcept {
    if (first > last)
        return 0;
    uint32_t count = 0;
    for (uint32_t index = first;; ++index) {
        if (matches(index))
            ++count;
        if (index == last)
            return count;
    }
}

/// Slots in a whole pool: one window per seat, plus the spare slot.
///
/// @param per_player slots in one window
/// @param seats windows in the pool
/// @return `per_player * seats + 1`
[[nodiscard]] constexpr int64_t pool_slot_count(int64_t per_player, int64_t seats) noexcept {
    return per_player * seats + 1;
}

/// The slot an exact request names, when it may be taken.
///
/// The request must lie in the seat's window and in the pool, and the slot
/// must be free. What makes a slot occupied is the game's own test, supplied
/// by the caller.
///
/// @param first first slot of the seat's window
/// @param last last slot of the seat's window
/// @param pool_count slots in the pool
/// @param index slot the request names
/// @param occupied true when a slot may not be taken
/// @return the index, or nothing when it may not be taken
template <class Occupied>
[[nodiscard]] std::optional<uint32_t> explicit_slot(
    uint32_t first, uint32_t last, uint32_t pool_count, uint32_t index, Occupied occupied
) noexcept {
    if (first > last || index >= pool_count || index < first || index > last)
        return std::nullopt;
    if (occupied(index))
        return std::nullopt;
    return index;
}

/// The free slot at one place in a seat's window, counting only free slots.
///
/// A place of 0 is the first free slot. What makes a slot occupied is the
/// game's own test, supplied by the caller: one game counts a slot with no
/// live unit, the other a slot with no type, and a caller may also hold a
/// slot back for a time.
///
/// @param first first slot of the seat's window
/// @param last last slot of the seat's window
/// @param ordinal place among the free slots, from 0
/// @param occupied true when a slot may not be taken
/// @return the slot at that place, or nothing when the window has fewer
template <class Occupied>
[[nodiscard]] std::optional<uint32_t>
nth_free_slot(uint32_t first, uint32_t last, uint32_t ordinal, Occupied occupied) noexcept {
    if (first > last)
        return std::nullopt;
    uint32_t seen = 0;
    for (uint32_t index = first;; ++index) {
        if (!occupied(index)) {
            if (seen == ordinal)
                return index;
            ++seen;
        }
        if (index == last)
            return std::nullopt;
    }
}

/// Clears the slot of a dead unit, so that a later creation may take it.
///
/// The slot's type index becomes 0, the given flag bits are cleared and the
/// unit points at the first type record. Every other field keeps its value.
///
/// @param unit record of the dead unit
/// @param cleared_flags the game's flag bits a free slot does not keep
/// @param first_type the game's reference to the first type record
template <class Unit, class TypeRef>
void clear_slot(Unit& unit, uint32_t cleared_flags, TypeRef first_type) noexcept {
    unit.type_index = 0;
    unit.flags = unit.flags & ~cleared_flags;
    unit.def = first_type;
}

/// An owner's unit count once one unit has left it.
struct OwnerCount {
    uint16_t left{}; ///< units still counted; a count of 0 wraps to 65535
    bool last{};     ///< true when the unit that left was the last one
};

/// Takes one unit off its owner's count.
///
/// @param count units the owner held
/// @return the count to store, and whether it reached zero
[[nodiscard]] constexpr OwnerCount release_from_owner(uint16_t count) noexcept {
    const auto left = static_cast<uint16_t>(count - 1u);
    return {left, left == 0};
}

} // namespace oa::sim::unit_slots_shared
