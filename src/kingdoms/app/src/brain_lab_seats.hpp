// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Brain Lab asks of a Kingdoms match's brains (oa/kingdoms/app/brain_play.hpp):
// it hears them as they play, reads them at a tick's end, and seats new code
// in place of running code. No other match uses it.
#pragma once

#include "oa/app/brain_package.hpp"
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/sim/brains/logs.hpp"
#include "oa/sim/brains/seat.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::data::script_host {
class Sandbox;
struct ScriptError;
} // namespace oa::data::script_host

namespace oa::kingdoms::app {

/// What hears a match's brains as they play. An empty hook hears nothing, and
/// the match plays the same with or without them.
struct BrainWatch {
    /// Passed to `stopped` and `cut`.
    void* context{};
    /// Each turn's lines of the brain log, and its samples.
    oa::sim::brains::LogHooks log{};
    /// Each line a brain prints.
    oa::sim::brains::PrintHooks prints{};
    /// A brain stopped: its seat, the match tick and the error.
    void (*stopped)(
        void* context, uint8_t seat, uint32_t tick, const oa::data::script_host::ScriptError& error
    ){};
    /// A turn was cut short: its seat, the match tick and where it was.
    void (*cut)(
        void* context, uint8_t seat, uint32_t tick, const oa::data::script_host::ScriptError& error
    ){};
};

/// What Brain Lab adds to a match it plays.
struct BrainLabSeating {
    BrainWatch watch{};
    /// The code to seat in place of what each seat names, by seat; a null
    /// entry is read as in any match. A replay plays the code its match had.
    std::array<std::shared_ptr<const oa::app::InstalledBrain>, OA_KINGDOMS_PLAYER_COUNT> packages{};
};

/// A seat's brain as Brain Lab reads it at the end of a tick.
struct BrainReading {
    /// Its sandbox; null for a seat the original computer player plays.
    const oa::data::script_host::Sandbox* sandbox{};
    uint64_t instructions{};              ///< every instruction it has run
    oa::sim::brains::SeatOrders orders{}; ///< its orders given and refused
    oa::sim::brains::SeatDebt debt{};     ///< what it owes for its turns
    std::string name{};                   ///< the name it gives itself, or its id
};

/// Reads a seat's brain. It changes nothing.
///
/// @param match the brain match, or null
/// @param seat the seat
[[nodiscard]] BrainReading brain_match_reading(BrainMatch* match, uint8_t seat);

/// Returns the code a seat plays, as it was read.
///
/// @param match the brain match, or null
/// @param seat the seat
/// @return null for a seat without a brain
[[nodiscard]] std::shared_ptr<const oa::app::InstalledBrain>
brain_match_package(const BrainMatch* match, uint8_t seat);

/// Reads a brain's folder by this game's rules.
///
/// @param folder the folder, whose name need not be the brain's id
/// @param[out] error why it was not read
/// @return the brain, or empty when `error` is set
[[nodiscard]] std::optional<oa::app::InstalledBrain>
read_seat_brain(const std::filesystem::path& folder, std::string& error);

/// Tells whether a folder is a Workbench copy of Classic Kingdoms.
///
/// The copy lies in Brains/Workbench under Classic Kingdoms' id. Its files
/// may no longer be Classic Kingdoms' own.
///
/// @param packages_folder the folder the Library installs in
/// @param folder the brain's folder
[[nodiscard]] bool classic_kingdoms_copy(
    const std::filesystem::path& packages_folder, const std::filesystem::path& folder
);

/// Returns the files a Workbench copy of an installed brain is made from in
/// place of its folder's: this build's own for Classic Kingdoms, however it
/// is installed.
///
/// @param packages_folder the folder the Library installs in
/// @param id the brain
/// @return the files, or nothing to copy the installed folder
[[nodiscard]] std::optional<std::vector<std::pair<std::string, std::vector<uint8_t>>>>
classic_kingdoms_files(const std::filesystem::path& packages_folder, std::string_view id);

/// Reloads a seat between two ticks: asks the running code for what it keeps,
/// closes it, and seats the new code with it.
///
/// New code that does not start leaves the seat to the original computer
/// player. The match's seat must already have had a brain.
///
/// @param match the brain match, or null
/// @param seat the seat
/// @param installed the new code
/// @param resolved its level and options
/// @param classic_calls the code is given Classic's calls
/// @return what came of it; `brain_match_stopped` names a failure
[[nodiscard]] oa::sim::brains::ReloadOutcome brain_match_reseat(
    BrainMatch* match,
    uint8_t seat,
    const oa::app::InstalledBrain& installed,
    const oa::app::ResolvedSeat& resolved,
    bool classic_calls
);

} // namespace oa::kingdoms::app
