// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The keyframes a replay holds, and which of them a jump restores. The reel
// holds no match and no saved bytes: each game stores those itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace oa::session::keyframes {

/// Ticks between the keyframes near the play head: ten seconds of game time.
inline constexpr uint32_t keyframe_near_interval_ticks = 300;
/// Ticks between the keyframes away from the play head: sixty seconds of game time.
inline constexpr uint32_t keyframe_far_interval_ticks = 1800;
/// How far either side of the play head the near interval holds: two minutes of game time.
inline constexpr uint32_t keyframe_near_window_ticks = 3600;
/// The most memory a replay's keyframes take on a computer.
inline constexpr std::size_t keyframe_budget_bytes = std::size_t{256} << 20;
/// The most memory a replay's keyframes take on iOS.
inline constexpr std::size_t keyframe_budget_bytes_ios = std::size_t{96} << 20;

/// One stretch of the replay a keyframe can jump into.
struct ReadySpan {
    uint32_t begin{}; ///< first tick, included
    uint32_t end{};   ///< last tick, included
};

/// How a seek moves: stay, restore a keyframe, or skip forward from here.
struct SeekPlan {
    enum class Kind : uint8_t { stay, restore, skip };
    Kind kind{Kind::stay};
    std::optional<uint32_t> restore_tick{}; ///< the keyframe to restore, when kind is restore
    bool past_furthest{};                   ///< the target is past the furthest point watched
};

/// Whether a keyframe is taken at this tick: the start, and every ten seconds.
///
/// @param play_tick the tick just reached
/// @return true at tick 0 and on the near interval
[[nodiscard]] bool keyframe_due(uint32_t play_tick) noexcept;

/// Whether a keyframe sits on a minute of game time.
///
/// @param play_tick the keyframe's tick
/// @return true when the tick is a multiple of the far interval
[[nodiscard]] bool keyframe_sparse(uint32_t play_tick) noexcept;

/// Whether a keyframe stays once the play head has moved on.
///
/// The start stays. Within two minutes of the play head every ten-second
/// keyframe stays. Further away, only the ones on a minute stay.
///
/// @param play_tick the keyframe's tick
/// @param head the play head
/// @return true when the keyframe is kept
[[nodiscard]] bool keyframe_kept(uint32_t play_tick, uint32_t head) noexcept;

/// The keyframes a replay holds, and which of them a jump restores.
///
/// The bytes are what the caller says each keyframe takes, plus the base.
/// Past the budget, the keyframe furthest from the play head goes first, and
/// of two equally far the dense one goes before the sparse one.
class KeyframeReel {
  public:

    /// A reel under the computer's keyframe budget.
    KeyframeReel() noexcept;

    /// Sets the bytes the base keyframe takes. They count toward the budget and are never dropped.
    ///
    /// @param bytes the base's size
    void set_base_bytes(std::size_t bytes) noexcept;

    /// Sets the most the keyframes, the base and one take's working memory may take.
    ///
    /// @param bytes the budget; the computer's when the caller leaves it
    void set_budget(std::size_t bytes) noexcept;

    /// The budget set_budget last set.
    ///
    /// @return that many bytes
    [[nodiscard]] std::size_t budget() const noexcept;

    /// The bytes the base takes.
    ///
    /// @return that many bytes
    [[nodiscard]] std::size_t base_bytes() const noexcept;

    /// Counts one take's working memory toward the budget, once, not once per keyframe.
    ///
    /// @param bytes the compress buffer and about one compress_bound of the writer's image;
    /// 0 when the session holds none
    void set_working_bytes(std::size_t bytes) noexcept;

    /// The working memory set_working_bytes last set.
    ///
    /// @return that many bytes
    [[nodiscard]] std::size_t working_bytes() const noexcept;

    /// Forgets one keyframe. A tick that is not held changes nothing.
    ///
    /// @param play_tick the tick
    void forget(uint32_t play_tick);

    /// Remembers a keyframe. A tick already held is replaced.
    ///
    /// @param play_tick the keyframe's tick
    /// @param bytes what the keyframe takes of memory
    void add(uint32_t play_tick, std::size_t bytes);

    /// Drops keyframes the schedule no longer keeps at this play head.
    ///
    /// @param head the play head
    /// @return the ticks that were dropped
    [[nodiscard]] std::vector<uint32_t> thin(uint32_t head);

    /// Drops keyframes until the reel fits the budget.
    ///
    /// @param head the play head the distance is measured from
    /// @return the ticks that were dropped
    [[nodiscard]] std::vector<uint32_t> evict(uint32_t head);

    /// The nearest keyframe at or before a tick.
    ///
    /// @param play_tick the tick
    /// @return that keyframe's tick, or nothing when none is early enough
    [[nodiscard]] std::optional<uint32_t> nearest_at_or_before(uint32_t play_tick) const;

    /// The next keyframe strictly after a tick.
    ///
    /// @param play_tick the tick
    /// @return that keyframe's tick, or nothing when none is later
    [[nodiscard]] std::optional<uint32_t> next_after(uint32_t play_tick) const;

    /// How a jump to a target moves, from the keyframes held.
    ///
    /// A target within what was watched restores the nearest keyframe at or
    /// before it. A target past the furthest point watched restores the latest
    /// keyframe still ahead of the play head, when there is one, and then
    /// skips. With no keyframe to restore, a jump back stays and a jump
    /// forward skips from here.
    ///
    /// @param current the play head
    /// @param target the tick to land on
    /// @param furthest the furthest tick watched
    /// @return the plan
    [[nodiscard]] SeekPlan plan_seek(uint32_t current, uint32_t target, uint32_t furthest) const;

    /// The spans the held keyframes cover up to the furthest tick watched.
    ///
    /// @param furthest the furthest tick watched
    /// @return each keyframe's span, the last one ending on furthest
    [[nodiscard]] std::vector<ReadySpan> ready_spans(uint32_t furthest) const;

    /// Whether a tick is held.
    ///
    /// @param play_tick the tick
    /// @return true when add kept it and nothing has dropped it
    [[nodiscard]] bool contains(uint32_t play_tick) const noexcept;

    /// How many keyframes are held.
    ///
    /// @return the count
    [[nodiscard]] std::size_t size() const noexcept;

    /// The bytes the base, the keyframes and one take's working memory take.
    ///
    /// @return the total
    [[nodiscard]] std::size_t total_bytes() const noexcept;

  private:

    struct Slot {
        uint32_t tick{};
        std::size_t bytes{};
        bool sparse{};
    };

    std::vector<Slot> slots_{};
    std::size_t base_bytes_{};
    std::size_t working_bytes_{};
    std::size_t budget_{};
};

} // namespace oa::session::keyframes
