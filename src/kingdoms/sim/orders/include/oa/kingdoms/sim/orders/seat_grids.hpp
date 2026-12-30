// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat sight grids, footprint grades, chain marks, and order sounds.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::orders {

/// Mark of a plot whose live gate is recorded in the gate list.
inline constexpr uint16_t plot_mark_gate_list = 0x2000;

/// Ground occupants of one footprint. At most one ground occupant stands on a
/// cell, so `capacity` must be at least the cell count. With duplicates
/// allowed, one slot can be recorded once per cell, which is still the cell
/// count. A further insert ends the program and names the list.
struct FootprintOccupants {
    uint16_t* slots{};
    int32_t count{};
    int32_t capacity{};
    /// Nonzero records a slot that is already present. Zero keeps one of each.
    uint8_t allow_duplicates{};
};

/// Grade of a footprint, then the ordinary occupants, then the gate occupants.
struct FootprintGrade {
    int32_t grade{};
    FootprintOccupants occupants{};
    FootprintOccupants gate_occupants{};
};

/// Calls the seat grid routines make. A null call ends the program and names it.
struct SeatGridHooks {
    void* context{};

    /// Builds the seat's squad table and may write `squads`. Called before the
    /// order object is considered.
    void (*alloc_squads)(void* context, KingdomsPlayer& seat){};

    /// Releases the seat's squad table and may clear `squads`.
    void (*free_squads)(void* context, KingdomsPlayer& seat){};

    /// Builds the seat's order table and returns the reference stored as
    /// `squad_group`. Called only when the seat is empty or its status is not
    /// 3.
    oa_ref32 (*init_seat_orders)(void* context, KingdomsPlayer& seat){};

    /// Releases the order table `squad_group` names. The caller then clears
    /// that field.
    void (*free_seat_orders)(void* context, oa_ref32 orders){};

    /// Fills the seat's build picture. Called after `squad_group` is stored.
    void (*fill_build_picture)(void* context, uint8_t seat_index){};

    /// Releases the seat's build picture. Called while `squad_group` is still
    /// set, before the order table is released.
    void (*release_build_picture)(void* context, uint8_t seat_index){};
};

/// Plays one order cue. A null call ends the program when a cue would play.
struct OrderSoundHooks {
    void* context{};

    /// Plays the cue `name` of a sound class. `mode` is 7 and `volume` is 127.
    /// The call writes no order state.
    void (*play_named_sound)(
        void* context, int32_t sound_class, const char* name, int32_t mode, int32_t volume
    ){};
};

/// Prepares one seat's sight grid, squad table, and order object.
///
/// Sets both the schedule and win/loss ticks and clears the three placement
/// fields. The seat owns the sight slot at its one-based index. Each side
/// is half the map and the byte count rounds up to a multiple of eight.
/// An empty seat, or a seat whose status is not 3, then receives an order
/// object and a build picture.
///
/// @param seat seat being prepared
/// @param game match whose tick and map size are read
/// @param los_grid sight bytes the caller owns, cleared when the size is not zero
/// @param los_capacity bytes available at `los_grid`
/// @param hooks squad table, order object, and build picture
/// @quirk A grid whose size is zero stores no token and does not read `los_grid`.
/// @quirk A sight grid shorter than the size ends the program and names the
///        line of sight grid.
void sim_init_seat_grids(
    KingdomsPlayer& seat,
    const KingdomsGame& game,
    uint8_t* los_grid,
    uint32_t los_capacity,
    const SeatGridHooks& hooks
);

/// Grades a definition's footprint and records the other live ground occupants.
///
/// Both occupant lists are emptied first. Off the map, mode 2 stores 7 and
/// every other mode stores -1. On the map a definition with no motion stores
/// -1, and any mode other than 1 stores 7 without reading the cells. Mode 1
/// starts at 7. A blocking feature, a height outside the water window, or a
/// slope past the dry or underwater limit stores -1. A live occupant other
/// than `excluded_slot` is recorded, in the gate list only when the cell's
/// gate mark is set and the occupant's definition is a gate. A cell with no
/// road mark drops a grade above 6 to 6.
///
/// @param def definition whose footprint, motion, slopes, and water depths are read
/// @param excluded_slot slot that is not recorded
/// @param packed_cell low half is the x cell and high half is the z cell, both signed
/// @param mode 1 scans the cells, and 2 keeps grade 7 when the rectangle is off the map
/// @param result grade and the two occupant lists
/// @param game map size, sea level, and feature count
/// @param plots cells of the map, row by row
/// @param features feature definitions, indexed by a plot's feature word
/// @param units unit records, indexed by a plot's ground occupant
/// @param definitions definitions of those units
/// @param classes movement classes. A definition's movement class of N names
///        `classes[N - 1]`, and 0 names none.
/// @return the grade stored in `result`
/// @quirk An occupant recorded on an earlier cell stays recorded when a later cell rejects.
/// @quirk A footprint side that is not positive is not walked. The grade stays 7 when that
///        rectangle still counts as on the map.
/// @quirk A continuation whose anchor word is at or above the feature index limit does not
///        reject the cell.
/// @quirk A continuation's anchor index is not compared with the feature count: only a
///        plain index at or above the count rejects. The anchor's flags decide.
/// @quirk A high corner below the low corner makes the slope compare negative, so it does
///        not fail the slope limit.
int32_t map_grade_footprint_occupants(
    const KingdomsUnitDef& def,
    uint16_t excluded_slot,
    int32_t packed_cell,
    int32_t mode,
    FootprintGrade& result,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const data::defs_movement::MovementClass> classes
);

/// Plays the cue for an order command.
///
/// A negative sound index plays nothing. `sound_override` is that index when it is not negative;
/// otherwise the definition's sound class is used, read as signed. A voice of zero plays "default".
/// Otherwise commands 1 and 2 play "attack", 5 and 6 play "guard", 7 plays "patrol", 14 plays
/// "move", and 15 plays "select". Every other command plays "default". The cue is played with mode
/// 7 and volume 127.
///
/// @param unit unit whose definition supplies the sound class
/// @param command order command
/// @param sound_override sound class to force, or a negative value to use the definition
/// @param voice zero plays the default cue for every command
/// @param definitions definitions, indexed by the unit
/// @param hooks named-cue player
/// @quirk A negative sound index does not call the player.
void sim_play_order_sound(
    const KingdomsUnit& unit,
    int32_t command,
    int32_t sound_override,
    int32_t voice,
    std::span<const KingdomsUnitDef> definitions,
    const OrderSoundHooks& hooks
);

} // namespace oa::kingdoms::sim::orders
