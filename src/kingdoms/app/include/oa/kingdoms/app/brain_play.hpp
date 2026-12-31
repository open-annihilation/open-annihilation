// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms match played by the shared brain host. The match keeps the
// seats. This header does not include that host.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::data::script_host {
struct Bank;
}

namespace oa::sim::brains {
struct TurnCosts;
}

namespace oa::kingdoms::sim::orders {
struct OrderQueueEnv;
struct OrderPieceEnv;
} // namespace oa::kingdoms::sim::orders

namespace oa::kingdoms::ui::screens_skirmish {
struct Battle;
}

namespace oa::kingdoms {
struct KingdomsWeapon;
}

namespace oa::ui::brain_picker {
struct Choice;
}

namespace oa::kingdoms::app {

struct BrainMatch;

/// Drops a brain match. A null pointer does nothing.
void destroy_brain_match(BrainMatch* match);

/// Deletes a brain match. The match type stays incomplete here.
struct BrainMatchDelete {
    /// Drops the match. A null pointer does nothing.
    void operator()(BrainMatch* match) const { destroy_brain_match(match); }
};

/// What one seat's brain gets beside the calls both games share
/// (src/brain_library.hpp).
struct BrainSeatExtras;

/// What Brain Lab adds to a match it plays (src/brain_lab_seats.hpp).
struct BrainLabSeating;

/// When a brain is seated.
enum class BrainSeating : uint8_t {
    /// Every brain at once.
    all,
    /// Only the brains that play from the match's first pass, before the
    /// first tick. The library's `classic_fingerprint` names them. A brain
    /// that cannot be seated is passed over without a word.
    first_pass,
    /// The brains `first_pass` left.
    rest,
};

/// A brain that could not take its seat, which the built-in player took.
struct BrainRefusal {
    uint8_t seat{};       ///< the seat
    std::string name{};   ///< the brain's name, or its id when it was not read
    std::string reason{}; ///< why it was not seated
};

/// What the running match hands a brain match. The pointers must outlive it.
struct BrainMatchSources {
    KingdomsGame* game{};
    const oa::data::mod_profile::ModProfile* profile{}; ///< the mod the match plays
    std::vector<std::string> expansions{};              ///< expansions available to this match
    KingdomsUnit* units{};
    int unit_count{};
    const KingdomsUnitDef* defs{};
    int def_count{};
    KingdomsPlayerPool* pools{};
    int pool_count{};
    sim::orders::OrderQueueEnv* queue{};
    /// The match's order pieces, which a factory order's count change uses.
    sim::orders::OrderPieceEnv* pieces{};
    /// The match's build-menu table, which each definition's build lists index.
    std::span<const uint16_t> products{};
    const KingdomsPlayerInfo* info{};
    int info_count{};
    uint32_t seed{1};
    /// The ticks the match runs for. Zero is a match a player plays: its own
    /// victory rules end it.
    uint64_t ticks{};
    std::string map_name{};
    /// The folder the Library installs in. Installed brains are in its Brains.
    std::filesystem::path packages_folder{};
    /// The room's match. Its choices play the computer players' seats alone.
    const ui::screens_skirmish::Battle* battle{};
    /// In a network room only the computers owned here have choices.
    std::span<const oa::ui::brain_picker::Choice> network{};
    /// Two library specs separated by a comma, or empty when `battle` names them.
    std::string_view brain_match{};
    /// One level for each seat of `brain_match`. Empty selects each brain's
    /// first level, and hard for a built-in seat.
    std::string_view brain_levels{};
    /// Whether `viewer` sees the unit in `slot` through that seat's own sight.
    /// Null sights nothing. The brain's seen list keeps enemies only.
    bool (*sees_unit)(void* context, uint8_t viewer, uint16_t slot){};
    /// Passed to `sees_unit`. Null when `sees_unit` is null.
    void* sees_context{};
    /// Weapon records, with an unused entry at index zero. Null leaves each
    /// type's weapon range unset.
    const oa::kingdoms::KingdomsWeapon* weapons{};
    int weapon_count{};
    /// Fills in what a seat's brain gets beside the shared calls, as the seat
    /// opens. Null gives it nothing more.
    void (*bind_extras)(
        void* context, uint8_t seat, bool full_awareness, BrainSeatExtras& extras
    ){};
    /// Passed to `bind_extras` and to the draw it returns.
    void* extras_context{};
    BrainSeating seating{BrainSeating::all};
    /// Gives every brain Classic's calls (oa::sim::brains::SeatSpec::classic_calls).
    /// Only a shadow asks for them: what its brains draw is put back.
    bool classic_calls{};
    /// Where a brain chosen in a room that cannot be seated is noted. The
    /// built-in player then takes its seat. Null refuses the match instead.
    std::vector<BrainRefusal>* refused{};
    /// What Brain Lab adds, and null in every other match.
    const BrainLabSeating* lab{};
    /// What each brain's turns may spend. For tests: the game leaves it null,
    /// and every brain has the default bank.
    const oa::data::script_host::Bank* bank{};
};

/// Seats the brains `sources` names.
///
/// An empty request returns null and leaves `error` empty: the match has no
/// brain report. A request that cannot be seated returns null and sets
/// `error`. The refusal is also written to `out` and to standard output.
/// Each option chosen for a seat is written to `out`, and so is each brain
/// seated in a match without a tick budget, which writes no report.
///
/// @param sources the match and the seats the command named
/// @param out the match report
/// @param[out] error empty on success, including when nothing was asked
/// @param opened what seating with `first_pass` returned, for `rest`. Its
///        seats stay as they are.
/// @return the seated match, or null
[[nodiscard]] std::unique_ptr<BrainMatch, BrainMatchDelete> open_brain_match(
    const BrainMatchSources& sources,
    std::ostream& out,
    std::string& error,
    std::unique_ptr<BrainMatch, BrainMatchDelete> opened = nullptr
);

/// Whether `seat` is played by a script that is still taking orders.
[[nodiscard]] bool brain_match_playing(const BrainMatch* match, uint8_t seat);

/// Runs one turn of the script on `seat`. A seat with no script does nothing.
/// A turn past its budget is owed, and one far past it is cut short; the
/// script plays on from its next turn. A script that owes too much rests: its
/// turns are skipped until it has paid enough back. Only an error, or turns
/// that hang, stop the script, and the original computer player plays on.
/// In a match without a tick budget the seat's first turn is written to
/// standard output.
void brain_match_play(BrainMatch* match, uint8_t seat);

/// Notes whether the match has ended after `tick`.
///
/// A monarch's death is that seat's loss. The shared end rule reads one when
/// the monarch is alive and zero when the monarch is dead. A match without a
/// tick budget is not ended here.
void brain_match_note(BrainMatch* match, uint32_t tick);

/// Whether `brain_match_note` has already ended the match.
[[nodiscard]] bool brain_match_ended(const BrainMatch* match);

/// How a seat's brain stopped.
struct BrainStop {
    bool stopped{};
    uint32_t tick{};
    std::string reason{};
    std::string name{}; ///< the name the brain gives itself
};

/// Whether, when and why a seat's brain stopped.
///
/// @param match the brain match, or null
/// @param seat the seat
[[nodiscard]] BrainStop brain_match_stopped(const BrainMatch* match, uint8_t seat);

/// What a seat's brain has spent on its turns so far.
///
/// @param match the brain match, or null
/// @param seat the seat
[[nodiscard]] oa::sim::brains::TurnCosts brain_match_costs(const BrainMatch* match, uint8_t seat);

/// Writes the shared brain-match report into `out`.
void write_brain_match_report(const BrainMatch* match, std::ostream& out);

} // namespace oa::kingdoms::app
