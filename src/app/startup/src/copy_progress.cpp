// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "copy_progress.hpp"

#include <algorithm>

namespace oa::app {

namespace first_run = oa::ui::first_run;

namespace {

/// How long a copy runs before its time left is said, in nanoseconds.
constexpr uint64_t time_left_after_ns = 5'000'000'000;
/// The time left comes from the speed over this window, in nanoseconds.
constexpr uint64_t rate_window_ns = 10'000'000'000;
/// Nanoseconds in a second.
constexpr double ns_per_second = 1.0e9;
/// The longest time left that is said, in seconds.
constexpr double most_seconds_left = 359999.0;

/// Returns a bar's filled part.
///
/// @param done how much is done
/// @param total the whole
/// @param whole the bar's whole
/// @return the filled part; none of it for a total of 0
int32_t bar_part(uint64_t done, uint64_t total, int32_t whole) {
    if (total == 0)
        return 0;
    return static_cast<int32_t>(
        std::min(done, total) * static_cast<uint64_t>(std::max(whole, int32_t{0})) / total
    );
}

} // namespace

void CopyRate::start() {
    notes_.clear();
}

void CopyRate::note(uint64_t now_ns, uint64_t bytes_done) {
    // Until bytes move there is one note, which stays at the present.
    if (notes_.empty() || (notes_.size() == 1 && notes_.back().second == bytes_done)) {
        notes_.assign(1, {now_ns, bytes_done});
        started_ns_ = now_ns;
        return;
    }
    if (notes_.back().second != bytes_done)
        notes_.emplace_back(now_ns, bytes_done);
    while (notes_.size() > 2 && now_ns - notes_.front().first > rate_window_ns)
        notes_.pop_front();
}

std::optional<uint32_t> CopyRate::seconds_left(uint64_t now_ns, uint64_t bytes_total) const {
    if (notes_.size() < 2 || now_ns - started_ns_ < time_left_after_ns)
        return std::nullopt;
    const auto& [first_ns, first_bytes] = notes_.front();
    const uint64_t bytes_done = notes_.back().second;
    if (now_ns <= first_ns || bytes_done <= first_bytes || bytes_total < bytes_done)
        return std::nullopt;
    const double seconds = static_cast<double>(now_ns - first_ns) / ns_per_second;
    const double rate = static_cast<double>(bytes_done - first_bytes) / seconds;
    return static_cast<uint32_t>(
        std::min(static_cast<double>(bytes_total - bytes_done) / rate, most_seconds_left)
    );
}

void count_copied(first_run::CopyView& view, const CopyProgress& progress, uint64_t bytes_before) {
    view.opening = false;
    view.done = bar_part(progress.bytes_done, progress.bytes_total, view.whole);
    const auto row =
        std::ranges::find(view.bundles, progress.bundle_id, &first_run::CopyBundle::id);
    if (row == view.bundles.end())
        return;
    if (progress.bytes_done > bytes_before)
        row->bytes_done =
            std::min(row->bytes_done + (progress.bytes_done - bytes_before), row->bytes);
    row->done = bar_part(row->bytes_done, row->bytes, row->whole);
    // The part whose bytes came last stays the one being copied until another
    // part's come, so a list always has a row to stop the copy at.
    for (first_run::CopyBundle& other : view.bundles) {
        if (other.phase == first_run::CopyPhase::copying && other.bytes_done >= other.bytes)
            other.phase = first_run::CopyPhase::done;
    }
    row->phase = first_run::CopyPhase::copying;
}

void fill_copied(first_run::CopyView& view) {
    view.opening = false;
    view.done = view.whole;
    for (first_run::CopyBundle& row : view.bundles) {
        row.bytes_done = row.bytes;
        row.done = row.whole;
        if (row.phase == first_run::CopyPhase::waiting)
            row.phase = first_run::CopyPhase::done;
    }
}

} // namespace oa::app
