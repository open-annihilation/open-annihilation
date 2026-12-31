// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clearing, placing and replacing a map feature, and leaving a dead unit's
// wreck. Each step is written once over an access the game supplies.
#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::sim::features_shared {

/// Feature word of an empty cell.
inline constexpr uint16_t no_feature = 0xffff;
/// Feature word of a covered cell. Its slot word holds the way back to the
/// anchor: rows in the low byte, columns in the high byte.
inline constexpr uint16_t covered_cell = 0xfffe;
/// Feature word of a blocked cell that holds no feature.
inline constexpr uint16_t marker_cell = 0xfffc;

/// Vertical speed of a wreck that sinks, in 16.16 units a tick.
inline constexpr int32_t wreck_sink_speed = -11468;

/// Returns the vertical speed a wreck at rest starts with when it falls to dry
/// ground: a first step down, from which gravity takes it.
///
/// @param height the wreck's height, in 16.16 units
/// @param ground the ground's height under it, in whole units
/// @return the speed in 16.16 units a tick; 0 for a wreck on the ground
[[nodiscard]] constexpr int32_t first_fall_speed(int32_t height, int32_t ground) noexcept {
    return int64_t{ground} * 0x10000 < height ? -1 : 0;
}

/// Row-major index of a cell. A step back past the first cell is negative.
using CellIndex = std::ptrdiff_t;
/// Index of a cell off the map.
inline constexpr CellIndex off_map = -1;

/// A record taken from the pool.
template <typename Record>
struct Claim {
    Record* record{}; ///< null when the pool is full
    uint16_t slot{};
};

/// Where a placed model stands and how it is turned.
template <typename Point, typename Angles>
struct Pose {
    Point position{};
    Angles angles{};
};

/// What place_wreck left on the map.
template <typename Record>
struct Wreck {
    Record* record{};           ///< null for a picture, a refused placement or a full pool
    uint16_t word{no_feature};  ///< form the wreck took
    CellIndex anchor = off_map; ///< off_map when there was nothing to place
    bool smokes{};              ///< false only when nothing was placed or a model lies in the water
};

/// Calls a step for each cell of a footprint, row by row, until one refuses.
///
/// @param access the game's cells
/// @param anchor cell of the footprint's first row and column
/// @param form definition giving the footprint
/// @param step takes the cell's index, row and column; false stops the walk
/// @return false when a step stopped the walk
template <typename Access, typename Step>
bool each_covered_cell(
    const Access& access, CellIndex anchor, const typename Access::Definition& form, Step&& step
) {
    const auto width = static_cast<int16_t>(form.footprint_x);
    const auto depth = static_cast<int16_t>(form.footprint_z);
    for (int32_t row = 0; row < depth; ++row)
        for (int32_t column = 0; column < width; ++column)
            if (!step(anchor + CellIndex{row} * access.columns() + column, row, column))
                return false;
    return true;
}

/// Removes the feature covering a cell.
///
/// Follows a covered cell back to its anchor once, releases the feature's
/// record, then empties the anchor and those cells of the footprint that are
/// still covered. Slot words keep their last value.
///
/// @param access the game's cells, definitions and pool
/// @param index cell to clear
/// @param force also remove an indestructible feature
/// @return true when a feature was removed
template <typename Access>
bool clear(Access& access, CellIndex index, bool force) {
    auto* anchor = access.cell(index);
    if (anchor == nullptr)
        return false;
    if (anchor->feature == covered_cell) {
        const uint16_t back = access.slot_word(*anchor);
        index -= CellIndex{back & 0xff} * access.columns() + (back >> 8);
        anchor = access.cell(index);
        if (anchor == nullptr)
            return false;
    }
    if (anchor->feature >= Access::first_reserved)
        return false;
    const auto* form = access.definition(anchor->feature);
    if (form == nullptr || (!force && access.is_indestructible(*form)))
        return false;
    access.before_removal(index, *form);
    if (access.has_record(*anchor))
        access.release(access.slot_word(*anchor), *form);
    const auto empty = [&access](auto& cell) {
        cell.feature = no_feature;
        access.set_has_record(cell, false);
    };
    empty(*anchor);
    each_covered_cell(access, index, *form, [&](CellIndex at, int32_t, int32_t) {
        auto* cell = access.cell(at);
        if (cell != nullptr && cell->feature == covered_cell)
            empty(*cell);
        return true;
    });
    access.footprint_changed(index, *form);
    return true;
}

/// Puts a feature on the map, clearing what its footprint covers.
///
/// The covered cells are cleared in row order. A feature that cannot be
/// removed, or a full pool, ends the placement and leaves the cells cleared
/// so far empty. A model takes a record; a picture does not. The marker word
/// is written as it is.
///
/// @param access the game's cells, definitions and pool
/// @param index anchor cell
/// @param word definition index, marker_cell or no_feature
/// @param position where a model stands, or null for the footprint's centre
/// @param angles how a model is turned, or null for no turn
/// @param seat placing seat, kept on the anchor cell
/// @return a placed model's record, otherwise null
template <typename Access>
typename Access::Record* place(
    Access& access,
    CellIndex index,
    uint16_t word,
    const typename Access::Point* position,
    const typename Access::Angles* angles,
    uint8_t seat
) {
    auto* anchor = access.cell(index);
    if (anchor == nullptr || word == no_feature)
        return nullptr;
    if (word == marker_cell) {
        anchor->feature = marker_cell;
        return nullptr;
    }
    const auto* form = access.definition(word);
    if (form == nullptr)
        return nullptr;
    const auto x = static_cast<int16_t>(index % access.columns());
    const auto z = static_cast<int16_t>(index / access.columns());
    if (x + static_cast<int16_t>(form->footprint_x) > access.columns() ||
        z + static_cast<int16_t>(form->footprint_z) > access.rows())
        return nullptr;
    if (!each_covered_cell(access, index, *form, [&](CellIndex at, int32_t, int32_t) {
            return access.cell(at)->feature == no_feature || clear(access, at, false);
        }))
        return nullptr;

    typename Access::Record* record = nullptr;
    uint16_t slot = 0;
    if (!access.is_picture(*form)) {
        const auto claim = access.take_record();
        if (claim.record == nullptr)
            return nullptr;
        record = claim.record;
        slot = claim.slot;
        access.begin_record(*record, word, x, z);
        access.set_pose(
            *record,
            {position != nullptr ? *position : access.centre(x, z, *form),
             angles != nullptr ? *angles : typename Access::Angles{}}
        );
        access.create_model(*record, *form);
    }
    access.set_has_record(*anchor, record != nullptr);
    access.set_slot_word(*anchor, slot);
    anchor->feature = word;
    access.set_seat(*anchor, seat);
    each_covered_cell(access, index, *form, [&](CellIndex at, int32_t row, int32_t column) {
        if (at == index)
            return true;
        auto& cell = *access.cell(at);
        access.set_has_record(cell, false);
        cell.feature = covered_cell;
        access.set_slot_word(cell, static_cast<uint16_t>(((column & 0xff) << 8) | (row & 0xff)));
        return true;
    });
    access.after_placement(index, *form, position);
    access.footprint_changed(index, *form);
    return record;
}

/// Swaps the feature anchored at a cell for its dead or reclaimed form.
///
/// A record marked as reclaimed also leaves the reclaimed form. The new form
/// takes the old model's position and turn. A feature that may not be cleared
/// stays.
///
/// @param access the game's cells, definitions and pool
/// @param x anchor column
/// @param z anchor row
/// @param reclaimed leave the reclaimed form
template <typename Access>
void replace(Access& access, int32_t x, int32_t z, bool reclaimed) {
    const CellIndex index = access.index_at(x, z);
    if (index == off_map)
        return;
    const auto& anchor = *access.cell(index);
    if (anchor.feature >= Access::first_reserved)
        return;
    const auto* form = access.definition(anchor.feature);
    if (form == nullptr)
        return;
    uint16_t next = reclaimed ? access.reclaimed_form(*form) : form->dead_feature;
    const bool force = reclaimed && Access::reclaim_clears_indestructible;
    if (!access.has_record(anchor)) {
        clear(access, index, force);
        place(access, index, next, nullptr, nullptr, Access::no_seat);
        return;
    }
    const auto* record = access.record(access.slot_word(anchor));
    if (record == nullptr)
        return;
    if (access.was_reclaimed(*record))
        next = access.reclaimed_form(*form);
    // The next placement may take this very record.
    const auto pose = access.pose(*record);
    clear(access, index, force);
    place(access, index, next, &pose.position, &pose.angles, Access::no_seat);
}

/// Leaves a dead unit's wreck on the map.
///
/// Follows the dead forms from the unit's first wreck. A model placed where
/// the ground is at or below sea level sinks and does not smoke; anywhere
/// else it rests. A picture has no record and always smokes.
///
/// @param access the game's definitions, ground and placement
/// @param word the unit's first wreck
/// @param level first wreck for values below two, then one dead form a level
/// @param x anchor column
/// @param z anchor row
/// @param pose where the unit died and how it was turned
/// @param seat the unit's seat
/// @param sinks false for a unit that is itself a feature, whose wreck stays
///        where it is in the water
/// @return the wreck; the caller starts its smoke
template <typename Access>
Wreck<typename Access::Record> place_wreck(
    Access& access,
    uint16_t word,
    int32_t level,
    int32_t x,
    int32_t z,
    const Pose<typename Access::Point, typename Access::Angles>& pose,
    uint8_t seat,
    bool sinks
) {
    for (; level > 1 && word < Access::first_reserved; --level) {
        const auto* form = access.wreck_form(word);
        if (form == nullptr)
            return {};
        word = form->dead_feature;
    }
    if (word >= Access::first_reserved)
        return {};
    const CellIndex anchor = access.index_at(x, z);
    if (anchor == off_map)
        return {};
    const bool in_water = access.ground_height(pose.position) <= access.sea_level();
    auto* record = access.place(anchor, word, pose, seat);
    if (record != nullptr && !in_water)
        access.rest(*record);
    else if (record != nullptr && sinks)
        access.sink(*record, wreck_sink_speed);
    return {record, word, anchor, record == nullptr || !in_water};
}

} // namespace oa::sim::features_shared
