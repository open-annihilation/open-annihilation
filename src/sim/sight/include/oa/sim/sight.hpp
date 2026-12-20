// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace oa::sim::sight {

/// World units per sight cell is `1 << cell_shift` (32 units).
inline constexpr int32_t cell_shift = 5;

/// Capacity of the bounded remembered-sight queue in both games.
inline constexpr int32_t queue_capacity = 20;

/// Extracts the signed whole-unit word from a 16.16 fixed-point coordinate.
///
/// @param fixed 16.16 coordinate bits
/// @return high 16 bits as a signed integer
[[nodiscard]] constexpr int16_t high_word(uint32_t fixed) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(fixed >> 16U));
}

/// Returns the 16-bit mapped-grid mask for a seat index.
///
/// Only the low five bits of `seat` select the shift; values 16 through 31
/// shift past the 16-bit word and yield 0.
///
/// @param seat seat bit index
/// @return single-bit mask in the low 16 bits, or 0
[[nodiscard]] constexpr uint16_t seat_bit(uint8_t seat) noexcept {
    return static_cast<uint16_t>(1U << (seat & 31U));
}

/// Tests whether a seat's mapped bit is set in a mapped-grid word.
///
/// @param word 16-bit mapped word for one sight cell
/// @param seat seat bit index (low five bits select)
/// @return true when the seat's bit is set
[[nodiscard]] constexpr bool mapped_bit_set(uint16_t word, uint8_t seat) noexcept {
    return (word & seat_bit(seat)) != 0;
}

/// Projects whole-unit coordinates onto the 32-unit sight grid.
///
/// The column is `x >> 5` and the row is `(z - (y >> 1)) >> 5`. Bounds compare
/// as unsigned so negative cells miss.
///
/// @param x whole-unit horizontal coordinate
/// @param y whole-unit height
/// @param z whole-unit depth coordinate
/// @param width sight grid width in cells
/// @param height sight grid height in cells
/// @return `{column, row}` inside the grid, or empty off the grid
[[nodiscard]] constexpr std::optional<std::array<int32_t, 2>>
cell_at(int16_t x, int16_t y, int16_t z, uint32_t width, uint32_t height) noexcept {
    const int32_t column = static_cast<int32_t>(x) >> cell_shift;
    const int32_t row = (static_cast<int32_t>(z) - (static_cast<int32_t>(y) >> 1)) >> cell_shift;
    if (static_cast<uint32_t>(column) >= width || static_cast<uint32_t>(row) >= height)
        return std::nullopt;
    return std::array<int32_t, 2>{column, row};
}

/// Index of the sight cell under whole-unit coordinates, row by width.
///
/// @param x whole-unit horizontal coordinate
/// @param y whole-unit height
/// @param z whole-unit depth coordinate
/// @param width sight grid width in cells
/// @param height sight grid height in cells
/// @return `row * width + column` inside the grid, or empty off the grid
[[nodiscard]] constexpr std::optional<std::size_t>
index_at(int16_t x, int16_t y, int16_t z, uint32_t width, uint32_t height) noexcept {
    const auto cell = cell_at(x, y, z, width, height);
    if (!cell)
        return std::nullopt;
    return static_cast<std::size_t>((*cell)[1]) * static_cast<std::size_t>(width) +
           static_cast<std::size_t>((*cell)[0]);
}

/// Index of the sight cell under a 16.16 point.
///
/// @param position signed 16.16 coordinates as bit patterns
/// @param width sight grid width in cells
/// @param height sight grid height in cells
/// @return `row * width + column` inside the grid, or empty off the grid
[[nodiscard]] constexpr std::optional<std::size_t>
point_index(const std::array<uint32_t, 3>& position, uint32_t width, uint32_t height) noexcept {
    return index_at(
        high_word(position[0]), high_word(position[1]), high_word(position[2]), width, height
    );
}

/// Projects a 16.16 point onto the 32-unit sight grid.
///
/// @param position signed 16.16 coordinates as bit patterns
/// @param width sight grid width in cells
/// @param height sight grid height in cells
/// @return `{column, row}` inside the grid, or empty off the grid
[[nodiscard]] constexpr std::optional<std::array<int32_t, 2>>
point_cell(const std::array<uint32_t, 3>& position, uint32_t width, uint32_t height) noexcept {
    return cell_at(
        high_word(position[0]), high_word(position[1]), high_word(position[2]), width, height
    );
}

/// Lowest stamp height: one whole unit above the given sea level.
///
/// @param level sea level in whole units
/// @return `(level + 1) << 16` as a 16.16 height
[[nodiscard]] constexpr int32_t floor_above_sea(int32_t level) noexcept {
    return static_cast<int32_t>((static_cast<uint32_t>(level) + 1U) << 16U);
}

/// Chooses between a mapped-bit result and a coverage-count result.
///
/// Only the selected test runs, so a caller whose other grid is absent
/// never reads it.
///
/// @param use_count whether line of sight selects the count grid
/// @param mapped_visible tests the mapped bit for the cell
/// @param count_visible tests the coverage count for the same cell
/// @return the selected result
template <class MappedVisible, class CountVisible>
[[nodiscard]] bool
visible_choice(bool use_count, MappedVisible mapped_visible, CountVisible count_visible) {
    return use_count ? count_visible() : mapped_visible();
}

/// Height change at or below this many whole units keeps a stamp in place.
inline constexpr int32_t restamp_height_slack = 5;

/// Where a moved stamp goes: its cell, its height and whether the cell
/// lies inside the height grid that bounds a new stamp.
struct RestampPlacement {
    int32_t cell_x{};
    int32_t cell_z{};
    int32_t height{};
    bool inside{};
};

/// Moves a stamp whose cell changed or whose height moved by more than
/// `restamp_height_slack`, in the order both games use: take the old
/// stamp off, record the new cell and height, then stamp inside the grid.
///
/// @param old_x cell the stamp now sits on
/// @param old_z row the stamp now sits on
/// @param old_height height the stamp now carries
/// @param place computes the new placement from the unit's position
/// @param remove_old takes the old stamp off
/// @param record stores the new cell and height
/// @param stamp stamps the new placement and marks mapped ground
/// @return the placement when the stamp moved, empty when it stayed
template <class Place, class RemoveOld, class Record, class Stamp>
std::optional<RestampPlacement> restamp_moved(
    int32_t old_x,
    int32_t old_z,
    int32_t old_height,
    Place place,
    RemoveOld remove_old,
    Record record,
    Stamp stamp
) {
    const RestampPlacement placed = place();
    const int32_t moved_height =
        old_height >= placed.height ? old_height - placed.height : placed.height - old_height;
    if (placed.cell_x == old_x && placed.cell_z == old_z && moved_height <= restamp_height_slack)
        return std::nullopt;
    remove_old();
    record(placed);
    if (placed.inside)
        stamp(placed);
    return placed;
}

/// Tests the near corner and diagonally opposite corner of a 16-unit plot footprint.
///
/// Each plot coordinate is scaled by 16 and wrapped to a signed 16-bit whole-unit
/// coordinate, placed in the high half of a 16.16 point with zero fraction.
///
/// @param x first plot column
/// @param z first plot row
/// @param width columns to the opposite corner
/// @param depth rows to the opposite corner
/// @param height ground height at the footprint
/// @param seen tests one 16.16 corner point in the viewer's sight grid
/// @return whether either corner is visible
template <class Seen>
bool footprint_visible(
    int16_t x, int16_t z, int16_t width, int16_t depth, int16_t height, Seen seen
) {
    constexpr int32_t plot_size = 16;
    const auto corner = [&](int32_t column, int32_t row) {
        return std::array<uint32_t, 3>{
            static_cast<uint32_t>(static_cast<uint16_t>(column * plot_size)) << 16U,
            static_cast<uint32_t>(static_cast<uint16_t>(height)) << 16U,
            static_cast<uint32_t>(static_cast<uint16_t>(row * plot_size)) << 16U
        };
    };
    return seen(corner(x, z)) || seen(corner(x + width, z + depth));
}

/// Tests the two upper near corners and then the two lower far corners.
/// Coordinates and extents are wrapping 16.16 words.
///
/// @param point upper near corner at the smaller x
/// @param width extent along x
/// @param height distance down to the far edge
/// @param depth extent along z
/// @param seen tests one corner in the viewer's sight grid
/// @return whether any corner is visible
template <class Seen>
bool corners_visible(
    std::array<uint32_t, 3> point, uint32_t width, uint32_t height, uint32_t depth, Seen seen
) {
    if (seen(point))
        return true;
    point[0] += width;
    if (seen(point))
        return true;
    point[2] += depth;
    point[1] -= height;
    if (seen(point))
        return true;
    point[0] -= width;
    return seen(point);
}

/// Marks the live units the viewer sees that no earlier pass has marked.
///
/// @param[in,out] units unit table without the reserved first slot
/// @param live flag of a unit in play
/// @param shown flag set on a unit the viewer sees
/// @param hidden tests whether a unit conceals itself
/// @param seen tests a unit's position in the viewer's sight grid
template <class Unit, class Hidden, class Seen>
void mark_seen(std::span<Unit> units, uint32_t live, uint32_t shown, Hidden hidden, Seen seen) {
    for (auto& unit : units)
        if ((unit.flags & (live | shown)) == live && !hidden(unit) && seen(unit))
            unit.flags |= shown;
}

/// Refills the mapped bits and each player's coverage before rebuilding unit sight.
///
/// @param[out] mapped mapped bytes to fill, empty to keep the explored ground
/// @param mapping whether ground starts unexplored
/// @param line_of_sight whether cells start unseen
/// @param players player slots in match order
/// @param coverage returns the player's span of counts, empty for an inactive slot
/// @param[in,out] units unit table including the reserved first slot
/// @param live selects the units that contribute sight
/// @param stamp rebuilds one unit's sight using the game's player references
template <class Player, class Coverage, class Unit, class Live, class Stamp>
void refill(
    std::span<std::byte> mapped,
    bool mapping,
    bool line_of_sight,
    std::span<Player> players,
    Coverage coverage,
    std::span<Unit> units,
    Live live,
    Stamp stamp
) {
    std::fill(mapped.begin(), mapped.end(), mapping ? std::byte{} : std::byte{0xff});
    for (std::size_t index = 0; index < players.size(); ++index) {
        auto cells = coverage(index, players[index]);
        using Count = typename decltype(cells)::value_type;
        std::fill(cells.begin(), cells.end(), line_of_sight ? Count{} : Count{1});
    }
    for (std::size_t index = 1; index < units.size(); ++index)
        if (live(units[index]))
            stamp(index, units[index]);
}

/// Computes the last tick on which a remembered sight is kept.
/// @param tick simulation tick at the time of the sight
/// @param duration ticks to add
/// @return the sum wrapping at 32 bits
[[nodiscard]] constexpr uint32_t deadline(uint32_t tick, int32_t duration) noexcept {
    return tick + static_cast<uint32_t>(duration);
}

/// Tests a sight deadline using unsigned ticks.
/// @param expiry last tick on which the sight is kept
/// @param tick current simulation tick
/// @return true after the deadline
[[nodiscard]] constexpr bool expired(uint32_t expiry, uint32_t tick) noexcept {
    return expiry < tick;
}

/// Closes gaps in queue order, leaving the unused tail intact.
/// @param[in,out] entries occupied part of the queue
/// @param tick current simulation tick
/// @param expiry reads a record's deadline by value
/// @return number of records kept
template <class Record, class Expiry>
int32_t compact(std::span<Record> entries, uint32_t tick, Expiry expiry) {
    auto out = entries.begin();
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (expired(expiry(*it), tick))
            continue;
        if (out != it)
            *out = *it;
        ++out;
    }
    return static_cast<int32_t>(out - entries.begin());
}

/// Removes expired stamps before moving any record. A stamp can change the
/// queue's end. The conditional pass tracks the initial count less removals,
/// while an unconditional pass takes its count from the compacted range.
///
/// @param[in,out] entries bounded store, including unused slots
/// @param[in,out] count occupied records
/// @param tick current simulation tick
/// @param always_compact close gaps even without a removal
/// @param expiry reads a record's deadline by value
/// @param remove takes one record's stamp out of coverage
template <class Record, std::size_t Capacity, class Expiry, class Remove>
void expire(
    Record (&entries)[Capacity],
    int32_t& count,
    uint32_t tick,
    bool always_compact,
    Expiry expiry,
    Remove remove
) {
    constexpr auto capacity = static_cast<int32_t>(Capacity);
    const auto end = [&] { return std::clamp(count, 0, capacity); };
    auto remaining = end();
    for (int32_t index = 0; index < end(); ++index) {
        if (expired(expiry(entries[index]), tick)) {
            remove(entries[index]);
            --remaining;
        }
    }
    if (always_compact || remaining != end()) {
        const auto size = static_cast<std::size_t>(end());
        const auto kept = compact(std::span{entries, size}, tick, expiry);
        count = always_compact ? kept : remaining;
    }
}

} // namespace oa::sim::sight
