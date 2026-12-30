// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The status-label table both games keep: append a block, order it by name,
// look a name up, and drop the live count.
//
// The record is the caller's. It is copied whole, and the only field this
// table reads is `name`, a NUL-terminated string. A game whose record carries
// further fields keeps them, because they move with the record. The caller
// also owns the storage and says how many records fit. An insert that would
// pass that capacity is refused and the table is left as it was; this table
// does not grow the storage.
//
// Names are ordered by ASCII case: A-Z and a-z compare equal, and every other
// byte compares as itself. The order is not stable. A range of 16 records or
// fewer is insertion-sorted. A longer range is a median-of-three quicksort
// that stops at runs of 16, then an insertion sort of those runs.
//
// A name that is not in the table looks up as index 0. After the blocks are
// registered, index 0 is the ready label, whose name is empty and so sorts
// first. The index is a byte.
//
// labels_clear sets the live count to zero and leaves the stored records
// where they are. A game that fills the table once and keeps it does not
// call labels_clear.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::ui::label_table {

/// Records at or below this length are left to the insertion sort.
inline constexpr std::ptrdiff_t insertion_run = 16;

/// Compares two label names, ignoring ASCII case.
///
/// @param a first name
/// @param b second name
/// @return negative when `a` sorts first, zero when they compare equal,
///         positive when `b` sorts first
[[nodiscard]] inline int compare_label_names(const char* a, const char* b) noexcept {
    for (;; ++a, ++b) {
        const auto ca = static_cast<unsigned char>(*a >= 'A' && *a <= 'Z' ? *a - 'A' + 'a' : *a);
        const auto cb = static_cast<unsigned char>(*b >= 'A' && *b <= 'Z' ? *b - 'A' + 'a' : *b);
        if (ca != cb || ca == 0)
            return static_cast<int>(ca) - static_cast<int>(cb);
    }
}

/// Orders two records by name, ignoring ASCII case.
///
/// @param a first record
/// @param b second record
/// @return whether `a`'s name sorts before `b`'s
template <typename Record>
[[nodiscard]] bool label_less(const Record& a, const Record& b) noexcept {
    return compare_label_names(a.name, b.name) < 0;
}

/// Tests whether a record's name sorts before a key, ignoring ASCII case.
///
/// @param record record whose name is compared
/// @param name key being looked up
/// @return whether the record's name sorts before `name`
template <typename Record>
[[nodiscard]] bool label_name_less(const Record& record, const char* name) noexcept {
    return compare_label_names(record.name, name) < 0;
}

namespace detail {

/// Sorts a short range with an insertion sort.
///
/// A record below the first moves to the front at once. The others move down
/// until an earlier record is not above them.
///
/// @param[in,out] first first record of the range
/// @param last one past the last record
/// @param less whether one record sorts before another
template <typename Record, typename Less>
void insertion_sort(Record* first, Record* last, Less less) noexcept {
    if (first == last)
        return;
    for (Record* next = first + 1; next != last; ++next) {
        const Record value = *next;
        Record* hole = next;
        if (less(value, *first)) {
            std::memmove(first + 1, first, static_cast<std::size_t>(next - first) * sizeof *first);
            *first = value;
            continue;
        }
        while (less(value, *(hole - 1))) {
            *hole = *(hole - 1);
            --hole;
        }
        *hole = value;
    }
}

/// Insertion-sorts a range whose every record has a smaller-or-equal record before it.
///
/// Past the first run every record has a smaller-or-equal record before it,
/// so the inner loop needs no bound check.
///
/// @param[in,out] first first record to place
/// @param last one past the last record
/// @param less whether one record sorts before another
template <typename Record, typename Less>
void unguarded_insertion_sort(Record* first, Record* last, Less less) noexcept {
    for (Record* next = first; next != last; ++next) {
        const Record value = *next;
        Record* hole = next;
        while (less(value, *(hole - 1))) {
            *hole = *(hole - 1);
            --hole;
        }
        *hole = value;
    }
}

/// Picks the median of three records.
///
/// @param a first record
/// @param b middle record
/// @param c last record
/// @param less whether one record sorts before another
/// @return the record that lies between the other two
template <typename Record, typename Less>
const Record&
median_of_three(const Record& a, const Record& b, const Record& c, Less less) noexcept {
    if (less(a, b)) {
        if (less(b, c))
            return b;
        return less(a, c) ? c : a;
    }
    if (less(a, c))
        return a;
    return less(b, c) ? c : b;
}

/// Partitions a range around a pivot record.
///
/// @param[in,out] first first record of the range
/// @param last one past the last record
/// @param pivot pivot record, a copy, so swaps do not move it
/// @param less whether one record sorts before another
/// @return the first record of the upper part
template <typename Record, typename Less>
Record* partition(Record* first, Record* last, const Record& pivot, Less less) noexcept {
    for (;;) {
        while (less(*first, pivot))
            ++first;
        --last;
        while (less(pivot, *last))
            --last;
        if (!(first < last))
            return first;
        const Record swap = *first;
        *first = *last;
        *last = swap;
        ++first;
    }
}

/// Quicksorts a range until every unsorted run is at most insertion_run records.
///
/// The pivot is the median of the first, middle and last records. The smaller
/// side is sorted by recursion and the larger one by the loop.
///
/// @param[in,out] first first record of the range
/// @param last one past the last record
/// @param less whether one record sorts before another
template <typename Record, typename Less>
void quicksort_runs(Record* first, Record* last, Less less) noexcept {
    while (last - first > insertion_run) {
        const Record pivot = median_of_three(*first, first[(last - first) / 2], *(last - 1), less);
        Record* middle = partition(first, last, pivot, less);
        if (middle - first < last - middle) {
            quicksort_runs(first, middle, less);
            first = middle;
        } else {
            quicksort_runs(middle, last, less);
            last = middle;
        }
    }
}

} // namespace detail

/// Sorts records by the given order, by name by default.
///
/// A median-of-three quicksort leaves runs of at most 16 records, which a
/// final insertion sort orders. Ranges of 16 or fewer are insertion-sorted
/// directly. The sort is not stable.
///
/// @param[in,out] first first record of the range
/// @param last one past the last record
/// @param less whether one record sorts before another
template <typename Record, typename Less = decltype(&label_less<Record>)>
void labels_sort(Record* first, Record* last, Less less = label_less<Record>) noexcept {
    if (last - first <= insertion_run) {
        detail::insertion_sort(first, last, less);
        return;
    }
    detail::quicksort_runs(first, last, less);
    detail::insertion_sort(first, first + insertion_run, less);
    detail::unguarded_insertion_sort(first + insertion_run, last, less);
}

/// Appends a block of records and re-sorts the live range by name.
///
/// @param[in,out] records storage the block joins
/// @param[in,out] count live records in `records`
/// @param capacity records that fit in `records`
/// @param block records to append
/// @param block_count records in `block`
/// @return false, with `records` and `count` unchanged, when the block does
///         not fit
template <typename Record>
bool labels_insert(
    Record* records, uint32_t* count, uint32_t capacity, const Record* block, uint32_t block_count
) noexcept {
    if (block_count > capacity - *count)
        return false;
    std::memcpy(records + *count, block, block_count * sizeof *block);
    *count += block_count;
    labels_sort(records, records + *count);
    return true;
}

/// Finds the first record whose name is not below the key.
///
/// @param first first record of a range sorted by name
/// @param last one past the last record
/// @param name key, compared ignoring ASCII case
/// @return the first record whose name does not sort before `name`, or `last`
template <typename Record>
[[nodiscard]] const Record*
labels_lower_bound(const Record* first, const Record* last, const char* name) noexcept {
    std::ptrdiff_t length = last - first;
    while (length > 0) {
        const std::ptrdiff_t half = length / 2;
        const Record* middle = first + half;
        if (label_name_less(*middle, name)) {
            first = middle + 1;
            length -= half + 1;
        } else {
            length = half;
        }
    }
    return first;
}

/// Looks a label up by name.
///
/// @param records records sorted by name
/// @param count live records
/// @param name label name, compared ignoring ASCII case
/// @return index of the record named exactly, or 0 when it is absent
template <typename Record>
[[nodiscard]] uint8_t
labels_find(const Record* records, uint32_t count, const char* name) noexcept {
    const Record* end = records + count;
    const Record* found = labels_lower_bound(records, end, name);
    if (found == end || compare_label_names(found->name, name) != 0)
        return 0;
    return static_cast<uint8_t>(found - records);
}

/// Returns the record at an index.
///
/// @param records live records
/// @param count live records
/// @param index label index
/// @return the record, or null when `index` is not below `count`
template <typename Record>
[[nodiscard]] const Record*
labels_entry(const Record* records, uint32_t count, uint8_t index) noexcept {
    return index < count ? &records[index] : nullptr;
}

/// Drops every live label by setting the count to zero.
///
/// The stored records are left in place and are no longer part of the table.
/// The record type is the caller's: this only needs to know that the count
/// is what makes a record live.
///
/// @param[in,out] count live records, set to zero
template <typename Record>
void labels_clear(uint32_t* count) noexcept {
    static_assert(sizeof(Record) > 0);
    *count = 0;
}

} // namespace oa::ui::label_table
