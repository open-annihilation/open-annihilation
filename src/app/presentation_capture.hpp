// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "presentation_interpolation.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/sim/match_runtime/script.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <vector>

namespace oa::app {

/// The presentation fields needed by a categorical global Dots frame or models.
enum class UnitPoseCapture { full, root };

/// Maps the presentation policy's root-capture choice onto the capture fields.
/// @param root_only this frame captures roots only
/// @return root fields when root_only, otherwise the complete rig
[[nodiscard]] inline UnitPoseCapture unit_pose_capture(bool root_only) noexcept {
    return root_only ? UnitPoseCapture::root : UnitPoseCapture::full;
}

/// One validated unit's canonical inputs and exclusive presentation history.
/// Pointers are non-null except script, and each motion occurs at most once.
/// Inputs remain unchanged until capture_unit_poses returns.
struct UnitCaptureItem {
    UnitMotion* motion{};
    const oa::Unit* unit{};
    const oa::sim::model_runtime::Instance* instance{};
    const oa::sim::match_runtime::ScriptInstance* script{};
    uint32_t generation{};
};

/// The actual work completed by a unit-pose capture. Units count new root
/// endpoints; a same-tick rig prime adds pieces and triplets without another
/// unit, and a unit whose rig is still the one captured adds neither.
struct UnitCaptureTotals {
    uint64_t units{}, pieces{}, triplets{};
};

/// One band's reused rate words and completed work; no two bands share it.
struct UnitCaptureBand {
    std::vector<int32_t> turns;
    UnitCaptureTotals totals{};
    std::exception_ptr failure;
    std::size_t failed_item{};
};

/// Storage kept between captures, bounded by actual pieces and pool threads.
struct UnitCaptureScratch {
    std::vector<int32_t> serial_turns;
    std::vector<UnitCaptureBand> bands;
};

/// Captures one history as capture_unit_poses does, when that needs no
/// storage, so that any thread may capture it: a history seen for the item's
/// generation whose two poses hold room for the unit's pieces, with room in
/// `turns` for three words a piece. A root capture needs neither.
///
/// @param item canonical inputs validated by the caller; no other thread
///        captures the same history at once
/// @param tick the tick captured
/// @param[in,out] turns the calling thread's rate words; their storage is kept
/// @param fields root-only capture never reads script rates or piece poses
/// @param[in,out] totals the work done, added to
/// @return false, noting nothing, for a history that needs storage, which the
///     caller captures with capture_unit_poses on a thread that may allocate
[[nodiscard]] bool capture_unit_pose_in_place(
    const UnitCaptureItem& item,
    uint32_t tick,
    std::vector<int32_t>& turns,
    UnitPoseCapture fields,
    UnitCaptureTotals& totals
);

/// Captures independent histories, joining the drawing workers before returning.
///
/// A unit whose model instance and script changed no piece pose or rate since
/// its current rig was captured (observe_unit_same_rig) keeps that rig and
/// reads only its root; any other reads its pieces and rates (observe_unit).
/// Both note the same history.
///
/// Missing pools, small batches, new generations and histories without enough
/// capacity use the original serial order. Parallel bands use preallocated
/// storage and the caller's floating-point control. Scratch allocation failure
/// falls back to serial capture; an unexpected worker failure is rethrown on
/// the caller after all bands finish, choosing the first item in input order.
///
/// @param items canonical inputs validated by the caller, in slot order
/// @param tick the tick captured, unchanged for the entire call
/// @param[in,out] scratch reusable rate storage
/// @param pool drawing workers; null captures on the caller alone
/// @param fields root-only capture never reads script rates or piece poses
/// @return counts of units, model pieces and logical VM triplet reads captured
[[nodiscard]] UnitCaptureTotals capture_unit_poses(
    std::span<const UnitCaptureItem> items,
    uint32_t tick,
    UnitCaptureScratch& scratch,
    oa::platform::job_pool::Pool* pool = nullptr,
    UnitPoseCapture fields = UnitPoseCapture::full
);

} // namespace oa::app
