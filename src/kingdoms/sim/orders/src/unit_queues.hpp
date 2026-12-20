// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's two order lists, as the shared order scheduler reads them.

#pragma once

#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::orders {

/// Bit of an order's marks that puts it on the unit's second list.
inline constexpr uint32_t second_list_mark = 0x20000u;
/// Bit set on a removed order that was not at the head of the primary list.
inline constexpr uint32_t detached_mark = 0x8000u;

/// A word inside a packed record. It may straddle an alignment boundary, so it
/// keeps the address of its bytes and copies a value in or out on each access.
struct Word {
    unsigned char* bytes{};

    /// Copies the word out of the record.
    ///
    /// @return the stored value
    operator uint32_t() const noexcept {
        uint32_t value;
        std::memcpy(&value, bytes, sizeof value);
        return value;
    }

    /// Copies a value into the record.
    ///
    /// @param value value to store
    void operator=(uint32_t value) const noexcept { std::memcpy(bytes, &value, sizeof value); }

    /// Copies the other word's value, not its address.
    ///
    /// @param other word to read
    void operator=(const Word& other) const noexcept { *this = uint32_t(other); }

    /// Sets bits of the stored word.
    ///
    /// @param bits bits to set
    void operator|=(uint32_t bits) const noexcept { *this = *this | bits; }

    /// Keeps only the given bits of the stored word.
    ///
    /// @param bits bits to keep
    void operator&=(uint32_t bits) const noexcept { *this = *this & bits; }
};

/// Gives a record's first byte, from which a packed field is addressed.
///
/// @param record packed record
/// @return its address as bytes
template <class Record>
[[nodiscard]] unsigned char* bytes_of(Record& record) noexcept {
    return reinterpret_cast<unsigned char*>(&record);
}

/// The list heads and order fields every scheduler call reads the same way.
struct UnitQueues {
    using Order = KingdomsOrder;
    using Link = Word;

    KingdomsUnit& unit;
    Link first;
    Link flagged;
    // A splice or a rotation holds the link into its order and the link out of
    // it while it walks the rest of the list, so each keeps its own address.
    Order* held{};
    Link incoming{}, outgoing{};

    /// Addresses the two list heads of a unit.
    ///
    /// @param owner unit whose lists are read and changed in place
    UnitQueues(KingdomsUnit& owner) noexcept
        : unit(owner), first{bytes_of(owner) + offsetof(KingdomsUnit, node_list)},
          flagged{bytes_of(owner) + offsetof(KingdomsUnit, flagged_node_list)} {}

    /// @return the head link of the primary list
    Link& primary() noexcept { return first; }

    /// @return the head link of the second list
    Link& secondary() noexcept { return flagged; }

    /// @return the link value that names no order
    uint32_t empty() const noexcept { return 0; }

    /// @param order order to read
    /// @return its kind byte, 0 for a blank order
    uint8_t kind(const Order& order) const noexcept { return order.kind; }

    /// @param order order to test
    /// @return true when its marks put it on the second list
    bool on_secondary(const Order& order) const noexcept {
        return (order.marks & second_list_mark) != 0;
    }

    /// Marks a removed order that was not at the head of the primary list.
    ///
    /// @param order order being removed
    void mark_detached(Order& order) const noexcept { order.marks |= detached_mark; }

    /// Points a link at an order's next word.
    ///
    /// @param order order whose next word is wanted
    /// @param held_slot slot of the held order, unread when none is held
    /// @param cursor link used when the order is neither held nor just before it
    /// @return the link that now addresses the word
    Link& link_at(Order& order, uint32_t held_slot, Link& cursor) noexcept {
        Link& link = held == &order                               ? outgoing
                     : held != nullptr && order.next == held_slot ? incoming
                                                                  : cursor;
        link.bytes = bytes_of(order) + offsetof(Order, next);
        return link;
    }
};

} // namespace oa::kingdoms::sim::orders
