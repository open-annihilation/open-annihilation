// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Chaining the feature pool and moving a record from one list onto another.
// The record type supplies the stride and the positions of the two links.
// The caller supplies the table, the heads and whether a slot outside the
// table is left untouched.
#pragma once

#include "oa/base/bytes.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace oa::sim::feature_lists {

namespace detail {

/// Reads a 32-bit head. A head sits in a packed record, possibly at an
/// address its type does not align to, so its bytes are read.
///
/// @param head address of the head
/// @return the signed index the head holds
[[nodiscard]] inline int32_t load_head(const int32_t* head) noexcept {
    return static_cast<int32_t>(oa::base::bytes::load_le32(reinterpret_cast<const uint8_t*>(head)));
}

/// Writes a 32-bit head through its bytes.
///
/// @param[out] head address of the head
/// @param value signed index stored
inline void store_head(int32_t* head, int32_t value) noexcept {
    oa::base::bytes::store_le32(reinterpret_cast<uint8_t*>(head), static_cast<uint32_t>(value));
}

} // namespace detail

/// The link that ends a list, in a record and in a head.
///
/// A record stores it in 16 bits. A head stores it in 32 bits, so an empty
/// head is the all-ones pattern.
inline constexpr int16_t empty_link = -1;

/// Clears a feature pool and chains its free slots in ascending order.
///
/// The caller sets the active and settled heads to empty_link and the free
/// head to zero. Every other byte in each record starts clear.
///
/// @param[out] records table with Capacity records, each with two signed links
template <int32_t Capacity, typename Record>
void initialize_free_list(Record* records) noexcept {
    static_assert(Capacity > 0 && Capacity <= INT16_MAX);
    static_assert(std::is_trivially_copyable_v<Record>);
    static_assert(std::is_same_v<decltype(Record::next), int16_t>);
    static_assert(std::is_same_v<decltype(Record::prev), int16_t>);
    std::memset(
        static_cast<void*>(records), 0, static_cast<std::size_t>(Capacity) * sizeof(Record)
    );
    for (int32_t slot = 0; slot < Capacity; ++slot) {
        records[slot].next = static_cast<int16_t>(slot + 1);
        records[slot].prev = static_cast<int16_t>(slot - 1);
    }
    records[0].prev = empty_link;
    records[Capacity - 1].next = empty_link;
}

/// Unlinks one record and pushes it onto the list whose head is `destination`.
///
/// `Record` has public `int16_t` members `next` and `prev`. Their positions
/// are that type's, and the stride from one record to the next is its size.
/// `next` and `prev` are signed indexes of another slot. When `prev` is
/// empty_link, the sign-extended `next` is written into the first of `heads`
/// whose value equals `slot`. Otherwise that previous record's `next` becomes
/// this record's `next`. When `next` is not empty, that record's `prev`
/// becomes this record's `prev`. This record's `prev` is then set empty, its
/// `next` becomes the low 16 bits of the destination head, and the destination
/// head becomes `slot`. When the new `next` is not empty, that record's `prev`
/// becomes the low 16 bits of `slot`.
///
/// The destination head is read after a searched head has been updated, so a
/// destination that is one of `heads` sees that update. A head is a signed
/// 32-bit index. A word stored unsigned is read and written at this address
/// as that signed index.
///
/// @param[in,out] records record table, one record per slot
/// @param slot record to move
/// @param[in,out] destination address of the destination list's 32-bit head
/// @param[in,out] heads heads searched when prev is empty, in search order
/// @param head_count heads to search
/// @param slot_limit records check_slot accepts; ignored when check_slot is false
/// @param check_slot when true, a missing table or an out-of-range slot is left untouched
/// @quirk A link other than empty_link is followed even when it names no record in the table.
template <typename Record>
void move_slot(
    Record* records,
    int32_t slot,
    int32_t* destination,
    int32_t* const* heads,
    int32_t head_count,
    uint32_t slot_limit,
    bool check_slot
) noexcept {
    static_assert(std::is_same_v<decltype(Record::next), int16_t>);
    static_assert(std::is_same_v<decltype(Record::prev), int16_t>);
    if (check_slot && (records == nullptr || slot < 0 || static_cast<uint32_t>(slot) >= slot_limit))
        return;
    Record& record = records[slot];
    const int16_t next = record.next;
    const int16_t previous = record.prev;
    if (previous == empty_link) {
        for (int32_t index = 0; index < head_count; ++index) {
            if (detail::load_head(heads[index]) == slot) {
                detail::store_head(heads[index], static_cast<int32_t>(next));
                break;
            }
        }
    } else {
        records[previous].next = next;
    }
    if (next != empty_link)
        records[next].prev = previous;
    record.prev = empty_link;
    record.next = static_cast<int16_t>(detail::load_head(destination));
    detail::store_head(destination, slot);
    if (record.next != empty_link)
        records[record.next].prev = static_cast<int16_t>(slot);
}

} // namespace oa::sim::feature_lists
