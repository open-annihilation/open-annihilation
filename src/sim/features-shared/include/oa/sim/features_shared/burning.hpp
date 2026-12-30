// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lighting a map feature, spreading its fire, burning it out, damaging it and
// starting the pictures that end it. Each step is written once over the
// access the placement steps use, with the members the README lists.
#pragma once

#include "oa/sim/features_shared/placement.hpp"

#include <cstdint>

namespace oa::sim::features_shared {

/// The pictures a record plays over its feature.
enum class Pictures : uint8_t {
    burning,
    dying,
    reclaimed,
};

/// Column and row of a cell.
struct CellAt {
    int32_t x{};
    int32_t z{};
};

/// Cells a fire reaches on each side of its own.
inline constexpr int32_t fire_reach = 3;
/// Steps a fire takes downwind. Each step is twice the wind.
inline constexpr int32_t fire_wind_steps = 5;
/// Bound of the draw that a neighbour's spread chance is held against.
inline constexpr uint32_t spread_chance_bound = 100;

/// Sets a feature alight.
///
/// The feature needs burning pictures, no record yet and a free record. Its
/// fire spreads once, after at least half its spark time and less than the
/// whole of it.
///
/// @param access the game's cells, definitions, pool and fire
/// @param x anchor column
/// @param z anchor row
/// @param remote the fire was lit on another machine: it does not spread
///        from here and is not announced
template <typename Access>
void light(Access& access, int32_t x, int32_t z, bool remote) {
    const CellIndex index = access.index_at(x, z);
    if (index == off_map)
        return;
    auto& anchor = *access.cell(index);
    if (anchor.feature >= Access::first_reserved || access.has_record(anchor))
        return;
    const auto* form = access.definition(anchor.feature);
    if (form == nullptr || !access.has_pictures(*form, Pictures::burning))
        return;
    const auto claim = access.take_record();
    if (claim.record == nullptr)
        return;
    access.begin_pictures(*claim.record, anchor.feature, x, z);
    access.set_has_record(anchor, true);
    access.set_slot_word(anchor, claim.slot);
    access.start_pictures(*claim.record, *form, Pictures::burning);
    const uint32_t half = static_cast<uint16_t>(form->spark_time) >> 1;
    access.set_burning(*claim.record, static_cast<uint8_t>(access.draw(half) + half), remote);
    access.fire_lit(x, z);
    if (!remote)
        access.announce_fire(x, z);
}

/// Spreads a fire to the features around it and downwind of it.
///
/// Every other cell of the square around the fire is tried in row order, then
/// each new cell reached in five steps of twice the wind. A flammable feature
/// with no record draws against its spread chance and is lit when the draw
/// is lower; no other cell draws. The burning feature's weapon fires last, at
/// the middle of its footprint.
///
/// @param access the game's cells, definitions, pool and fire
/// @param form the burning feature's definition
/// @param x the fire's anchor column
/// @param z the fire's anchor row
template <typename Access>
void spread_fire(Access& access, const typename Access::Definition& form, int32_t x, int32_t z) {
    const auto try_light = [&access](int32_t at_x, int32_t at_z) {
        const CellIndex index = access.index_at(at_x, at_z);
        if (index == off_map)
            return;
        const auto& cell = *access.cell(index);
        if (cell.feature >= Access::first_reserved || access.has_record(cell))
            return;
        const auto* near = access.definition(cell.feature);
        if (near == nullptr || !access.is_flammable(*near))
            return;
        if (static_cast<int32_t>(access.draw(spread_chance_bound)) <
            static_cast<int32_t>(static_cast<uint8_t>(near->spread_chance)))
            light(access, at_x, at_z, false);
    };
    for (int32_t at_z = z - fire_reach; at_z <= z + fire_reach; ++at_z)
        for (int32_t at_x = x - fire_reach; at_x <= x + fire_reach; ++at_x)
            if (at_x != x || at_z != z)
                try_light(at_x, at_z);
    // The trail is kept in 16.16 cells and wraps as 32 bits do.
    auto trail_x = static_cast<uint32_t>(x) << 16;
    auto trail_z = static_cast<uint32_t>(z) << 16;
    CellAt last{x, z};
    for (int32_t step = 0; step < fire_wind_steps; ++step) {
        trail_x += 2u * static_cast<uint32_t>(access.wind_x());
        trail_z += 2u * static_cast<uint32_t>(access.wind_z());
        const CellAt next{static_cast<int16_t>(trail_x >> 16), static_cast<int16_t>(trail_z >> 16)};
        if (next.x == last.x && next.z == last.z)
            continue;
        try_light(next.x, next.z);
        last = next;
    }
    if (form.burn_weapon != 0)
        access.burn(form, access.centre(static_cast<int16_t>(x), static_cast<int16_t>(z), form));
}

/// Swaps a feature whose fire has ended for its burnt form.
///
/// The burnt form is read before the feature is cleared, because clearing
/// frees the record. A feature with no burnt form leaves nothing.
///
/// @param access the game's cells, definitions and pool
/// @param record the finished fire's record
template <typename Access>
void burn_out(Access& access, const typename Access::Record& record) {
    const CellAt at = access.anchor_of(record);
    const CellIndex index = access.index_at(at.x, at.z);
    if (index == off_map)
        return;
    const auto* form = access.definition(access.form_of(record));
    const uint16_t next = form != nullptr ? form->burnt_feature : no_feature;
    clear(access, index, false);
    if (next != no_feature)
        place(access, index, next, nullptr, nullptr, Access::no_seat);
}

/// Starts the pictures that end a feature, or swaps it at once.
///
/// Follows a covered cell back to its anchor once. A picture with pictures
/// for this end plays them in a new record, and is swapped when they finish;
/// one that already has a record is left alone, and so is one that finds the
/// pool full. Any other feature is swapped for its dead or reclaimed form at
/// once.
///
/// @param access the game's cells, definitions and pool
/// @param x column of a cell of the feature
/// @param z row of a cell of the feature
/// @param reclaimed the feature was reclaimed, not destroyed
template <typename Access>
void start_ending(Access& access, int32_t x, int32_t z, bool reclaimed) {
    CellIndex index = access.index_at(x, z);
    if (index == off_map)
        return;
    auto* anchor = access.cell(index);
    if (anchor->feature == covered_cell) {
        const uint16_t back = access.slot_word(*anchor);
        x -= back >> 8;
        z -= back & 0xff;
        index = access.index_at(x, z);
        if (index == off_map)
            return;
        anchor = access.cell(index);
    }
    if (anchor->feature >= Access::first_reserved)
        return;
    const auto* form = access.definition(anchor->feature);
    if (form == nullptr)
        return;
    if (reclaimed && access.start_own_reclaim(*anchor, x, z))
        return;
    const Pictures kind = reclaimed ? Pictures::reclaimed : Pictures::dying;
    if (!access.is_picture(*form) || !access.has_pictures(*form, kind)) {
        replace(access, x, z, reclaimed);
        return;
    }
    if (access.has_record(*anchor))
        return;
    const auto claim = access.take_record();
    if (claim.record == nullptr)
        return;
    access.begin_pictures(*claim.record, anchor->feature, x, z);
    access.set_has_record(*anchor, true);
    access.set_slot_word(*anchor, claim.slot);
    access.start_pictures(*claim.record, *form, kind);
    access.set_ending(*claim.record, reclaimed);
}

/// Damages the feature anchored at a cell.
///
/// A hit that starts fires lights a flammable feature that has no record,
/// and does no damage. Any other hit adds to the feature's damage: in its
/// cell's slot word while it has no record, and in the record of a model. A
/// picture with a record takes none. The feature ends when its damage
/// reaches its hit points, and the end is announced.
///
/// @param access the game's cells, definitions, pool and fire
/// @param index anchor cell
/// @param x anchor column
/// @param z anchor row
/// @param hit what struck the feature
/// @quirk A model's damage is kept in 16 bits and wraps before it is held
///        against the hit points. A feature with no record is held against
///        the whole sum.
template <typename Access>
void damage(
    Access& access, CellIndex index, int32_t x, int32_t z, const typename Access::Hit& hit
) {
    if (!access.features_take_damage())
        return;
    auto* cell = access.cell(index);
    if (cell == nullptr || cell->feature >= Access::first_reserved)
        return;
    const auto* form = access.definition(cell->feature);
    if (form == nullptr || access.is_indestructible(*form))
        return;
    if (access.settled_elsewhere(hit, x, z))
        return;
    const uint16_t amount = access.amount(hit);
    const auto hit_points = static_cast<uint16_t>(form->damage);
    if (!access.has_record(*cell)) {
        if (access.is_flammable(*form) && access.starts_fire(hit)) {
            light(access, x, z, false);
            return;
        }
        const uint32_t taken = uint32_t{amount} + access.slot_word(*cell);
        if (taken < hit_points) {
            access.set_slot_word(*cell, static_cast<uint16_t>(taken));
            return;
        }
    } else {
        if (access.is_picture(*form))
            return;
        auto* record = access.record(access.slot_word(*cell));
        if (record == nullptr)
            return;
        const CellAt at = access.anchor_of(*record);
        if (at.x != x || at.z != z)
            return;
        const auto taken = static_cast<uint16_t>(access.damage(*record) + amount);
        access.set_damage(*record, taken);
        if (taken < hit_points)
            return;
    }
    start_ending(access, x, z, false);
    access.announce_destroyed(x, z);
}

} // namespace oa::sim::features_shared
