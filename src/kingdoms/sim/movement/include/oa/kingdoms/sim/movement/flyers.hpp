// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The footprint a flying unit leaves on the map, and the list of flyers that
// share a cell.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// Units the footprint walk may touch. `end` is included.
///
/// A slot is the unit's index in this window. Slot 0 is the first unit. A
/// window with no units makes every lookup miss.
struct FlyerUnits {
    KingdomsUnit* begin{};
    KingdomsUnit* end{};
};

/// Unit definitions addressed by `KingdomsUnit::def`. Reference 0 is none.
struct FlyerDefinitions {
    const KingdomsUnitDef* items{};
    int32_t count{};
};

/// Calls the footprint walk does not make itself.
///
/// The track list holds seven slots. Append and remove are the list's own
/// routines. Each one takes the unit as the object and the slot as a 16-bit
/// pool index, and the return is ignored. An unset hook ends the program and
/// names the call.
///
/// Append stores nothing when the slot is the unit's own slot. A count of
/// seven, a count above seven, or a count below minus one marks the list
/// overflowed (the count becomes minus one) and stores nothing. Otherwise the
/// slot is written at the count and the count grows by one.
///
/// Remove leaves the list alone when the slot is the unit's own slot. A count
/// above seven or below minus one marks the list overflowed and removes
/// nothing. A count of minus one returns. Otherwise every entry but the last
/// is searched, a match is replaced by the last entry, and the count shrinks
/// by one whether or not the slot was there.
struct FlyerHooks {
    void* context{};

    /// Appends one slot. The track list's append binds this.
    void (*append_track)(void* context, KingdomsUnit& unit, uint16_t slot){};

    /// Removes one slot. The track list's remove binds this.
    void (*remove_track)(void* context, KingdomsUnit& unit, uint16_t slot){};
};

/// What the footprint walk reads besides the match record.
///
/// The match record keeps the map size. The plot array, the unit window, the
/// definition table and the generator state are not addressable through that
/// record here, so the caller passes them beside it.
struct FlyerWorld {
    /// Map plots, row by row. The air occupant is the word these routines
    /// read and write. An index outside this span ends the program and names
    /// `plots`.
    std::span<sim::map::MapPlot> plots{};
    FlyerUnits units{};
    FlyerDefinitions definitions{};

    /// Shared generator. A draw with no state ends the program and names
    /// `random_state`. No draw leaves the state untouched.
    uint32_t* random_state{};
    FlyerHooks hooks{};
};

/// Reports whether `slot` is in the unit's track list.
///
/// The result is 1 when it is present and 0 otherwise. A count above seven,
/// and a count that is not positive, is 0: the seven entries are not read.
/// A count past those seven entries is not a longer list.
///
/// @param unit unit whose track list is scanned
/// @param slot pool index to look for
/// @return 1 when the slot is one of the entries in use, otherwise 0
[[nodiscard]] int32_t flyer_track_holds(const KingdomsUnit& unit, uint16_t slot) noexcept;

/// Stamps one flying unit's footprint onto the map plots.
///
/// A unit that is not alive is left untouched. A unit that is not in the air,
/// or whose footprint does not lie on the map, stores the unset cell in both
/// saved cells and does not write a plot. The unset cell is `0xd8f1`.
///
/// An empty plot takes this unit's slot. A plot that already holds `0xffff`,
/// or a slot that is missing, dead, or has a negative track count, marks this
/// unit's list overflowed. A negative count is minus one through minus 128.
/// Overflow stores `0xffff` in the plot and minus one in the track count.
///
/// When several live flyers cover the cell, each list gains the other's slot
/// unless it already holds it, and one of them is drawn for the plot. At most
/// seven are remembered. One more marks the plot `0xffff` and marks each of
/// those lists overflowed. The draw uses the shared generator. The footprint
/// rectangle is the one read on entry; the cell compared against a neighbour
/// is read again for that plot. After the rectangle, the live cell is copied
/// into the saved cell.
///
/// A count above seven while a neighbour's list is scanned ends the program
/// and names `track_count`.
///
/// @param[in,out] unit flying unit whose footprint is stamped
/// @param[in,out] game match whose width and height bound the footprint
/// @param[in,out] world plots, units, definitions, generator and track hooks
void sim_step_flyers_second(KingdomsUnit& unit, KingdomsGame& game, FlyerWorld& world);

/// Clears or restores the footprint a flying unit last wrote.
///
/// A unit that is not alive is left untouched. A saved footprint that does
/// not lie on the map sets the track count to 0 and does not write a plot.
/// `clear` set writes an empty occupant through the saved rectangle, sets the
/// track count to 0, and does not update any other list.
///
/// `clear` clear puts the flyers that still cover each saved cell back into
/// the plot. Coverage uses each flyer's saved cell and its footprint, not the
/// cell it is in now. The draw uses the shared generator. A bound of one
/// returns the only flyer and does not advance the generator. A plot that
/// holds `0xffff` becomes empty and forces the pool walk below.
///
/// Afterwards the lists that hold this unit drop it, and the track count
/// becomes 0. The count is read again for every entry. When the count was
/// already minus one, or a saved plot held `0xffff`, that walk is the whole
/// pool instead: every alive unit whose definition can fly and whose list
/// holds this unit drops it. An alive unit whose definition does not resolve
/// ends the program and names `unit definition`. A pool with no window ends
/// the program and names `units`. A count past the seven entries ends the
/// program and names `track_count`.
///
/// @param[in,out] unit flying unit whose saved footprint is visited
/// @param[in,out] game match whose width and height bound the footprint
/// @param clear true to clear the footprint, false to restore it
/// @param[in,out] world plots, units, definitions, generator and track hooks
void sim_step_flyers_first(KingdomsUnit& unit, KingdomsGame& game, bool clear, FlyerWorld& world);

/// Ends the program and names `sim_step_flyers_first`.
///
/// This call has the unit, the match and whether to clear, and not the plot
/// array, the unit window, the definitions or the generator. Those are what
/// `FlyerWorld` carries. A caller that has them uses the call above.
///
/// @param unit flying unit
/// @param game match
/// @param clear true to clear the footprint, false to restore it
void sim_step_flyers_first(KingdomsUnit& unit, KingdomsGame& game, bool clear);

} // namespace oa::kingdoms::sim::movement
