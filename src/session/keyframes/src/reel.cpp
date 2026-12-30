// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/session/keyframes/reel.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace oa::session::keyframes {
namespace {

uint32_t head_distance(uint32_t play_tick, uint32_t head) noexcept {
    return play_tick > head ? play_tick - head : head - play_tick;
}

} // namespace

bool keyframe_due(uint32_t play_tick) noexcept {
    return play_tick == 0 || play_tick % keyframe_near_interval_ticks == 0;
}

bool keyframe_sparse(uint32_t play_tick) noexcept {
    return play_tick % keyframe_far_interval_ticks == 0;
}

bool keyframe_kept(uint32_t play_tick, uint32_t head) noexcept {
    if (play_tick == 0)
        return true;
    if (head_distance(play_tick, head) <= keyframe_near_window_ticks)
        return true;
    return keyframe_sparse(play_tick);
}

KeyframeReel::KeyframeReel() noexcept : budget_(keyframe_budget_bytes) {
}

void KeyframeReel::set_base_bytes(std::size_t bytes) noexcept {
    base_bytes_ = bytes;
}

void KeyframeReel::set_budget(std::size_t bytes) noexcept {
    budget_ = bytes;
}

std::size_t KeyframeReel::budget() const noexcept {
    return budget_;
}

std::size_t KeyframeReel::base_bytes() const noexcept {
    return base_bytes_;
}

void KeyframeReel::set_working_bytes(std::size_t bytes) noexcept {
    working_bytes_ = bytes;
}

std::size_t KeyframeReel::working_bytes() const noexcept {
    return working_bytes_;
}

void KeyframeReel::forget(uint32_t play_tick) {
    for (auto found = slots_.begin(); found != slots_.end(); ++found) {
        if (found->tick != play_tick)
            continue;
        slots_.erase(found);
        return;
    }
}

void KeyframeReel::add(uint32_t play_tick, std::size_t bytes) {
    const bool sparse = keyframe_sparse(play_tick);
    for (Slot& slot : slots_) {
        if (slot.tick != play_tick)
            continue;
        slot.bytes = bytes;
        slot.sparse = sparse;
        return;
    }
    slots_.push_back(Slot{play_tick, bytes, sparse});
    std::sort(slots_.begin(), slots_.end(), [](const Slot& earlier, const Slot& later) {
        return earlier.tick < later.tick;
    });
}

std::vector<uint32_t> KeyframeReel::thin(uint32_t head) {
    std::vector<uint32_t> dropped;
    std::vector<Slot> kept;
    kept.reserve(slots_.size());
    for (const Slot& slot : slots_) {
        if (keyframe_kept(slot.tick, head))
            kept.push_back(slot);
        else
            dropped.push_back(slot.tick);
    }
    slots_ = std::move(kept);
    return dropped;
}

std::vector<uint32_t> KeyframeReel::evict(uint32_t head) {
    std::vector<uint32_t> dropped;
    while (total_bytes() > budget_ && !slots_.empty()) {
        std::size_t victim = 0;
        for (std::size_t index = 1; index < slots_.size(); ++index) {
            const Slot& candidate = slots_[index];
            const Slot& chosen = slots_[victim];
            const uint32_t candidate_distance = head_distance(candidate.tick, head);
            const uint32_t chosen_distance = head_distance(chosen.tick, head);
            const bool further = candidate_distance > chosen_distance;
            const bool same_distance = candidate_distance == chosen_distance;
            // Equally far: the dense one goes before the sparse one, and the
            // earlier tick before the later, so the choice does not depend on order.
            const bool dense_first = same_distance && !candidate.sparse && chosen.sparse;
            const bool earlier =
                same_distance && candidate.sparse == chosen.sparse && candidate.tick < chosen.tick;
            if (further || dense_first || earlier)
                victim = index;
        }
        dropped.push_back(slots_[victim].tick);
        slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(victim));
    }
    return dropped;
}

std::optional<uint32_t> KeyframeReel::nearest_at_or_before(uint32_t play_tick) const {
    std::optional<uint32_t> found;
    for (const Slot& slot : slots_) {
        if (slot.tick <= play_tick)
            found = slot.tick;
    }
    return found;
}

std::optional<uint32_t> KeyframeReel::next_after(uint32_t play_tick) const {
    for (const Slot& slot : slots_) {
        if (slot.tick > play_tick)
            return slot.tick;
    }
    return std::nullopt;
}

SeekPlan KeyframeReel::plan_seek(uint32_t current, uint32_t target, uint32_t furthest) const {
    SeekPlan plan;
    if (target == current)
        return plan;
    plan.past_furthest = target > furthest;
    if (!plan.past_furthest) {
        const std::optional<uint32_t> key = nearest_at_or_before(target);
        if (!key) {
            plan.kind = target > current ? SeekPlan::Kind::skip : SeekPlan::Kind::stay;
            return plan;
        }
        if (*key == current) {
            plan.kind = SeekPlan::Kind::skip;
            return plan;
        }
        plan.kind = SeekPlan::Kind::restore;
        plan.restore_tick = key;
        return plan;
    }
    plan.kind = SeekPlan::Kind::skip;
    std::optional<uint32_t> ahead;
    for (const Slot& slot : slots_) {
        if (slot.tick > current && slot.tick <= furthest)
            ahead = slot.tick;
    }
    if (ahead) {
        plan.kind = SeekPlan::Kind::restore;
        plan.restore_tick = ahead;
    }
    return plan;
}

std::vector<ReadySpan> KeyframeReel::ready_spans(uint32_t furthest) const {
    std::vector<uint32_t> held;
    for (const Slot& slot : slots_) {
        if (slot.tick <= furthest)
            held.push_back(slot.tick);
    }
    std::vector<ReadySpan> spans;
    for (std::size_t index = 0; index < held.size(); ++index) {
        const uint32_t begin = held[index];
        const bool has_next = index + 1 < held.size();
        const uint32_t end = has_next ? held[index + 1] - 1 : furthest;
        if (end >= begin)
            spans.push_back(ReadySpan{begin, end});
    }
    return spans;
}

bool KeyframeReel::contains(uint32_t play_tick) const noexcept {
    for (const Slot& slot : slots_) {
        if (slot.tick == play_tick)
            return true;
    }
    return false;
}

std::size_t KeyframeReel::size() const noexcept {
    return slots_.size();
}

std::size_t KeyframeReel::total_bytes() const noexcept {
    std::size_t total = base_bytes_ + working_bytes_;
    for (const Slot& slot : slots_)
        total += slot.bytes;
    return total;
}

} // namespace oa::session::keyframes
