// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Repeat and Pause of each factory (orders.factory-repeat).
//
// A factory that repeats queues one more of each unit it finishes, and a paused
// one starts and works on nothing. Which orders that touches is the game's.
// The flags belong to the factory's owner. They are kept in a save, and left
// out of what the players' machines compare: a machine that never sets them
// still agrees on the world.
#pragma once

#include "oa/sim/rule_state.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace oa::sim::factory_controls {

/// The table's name in a match's rule state and its saves.
inline constexpr const char* table_name = "factory-repeat";

/// The flags of every unit slot of a match, one byte a slot.
class FactoryControls {
  public:

    /// Keeps flags for a match, all off, and adds their table to its rule
    /// state. The object must stay where it is while the rule state is used.
    ///
    /// @param slots how many unit slots the match has
    /// @param[in,out] state the match's rule state
    /// @return false when the table does not fit
    [[nodiscard]] bool start(std::size_t slots, rule_state::RuleState& state);

    /// @return true when the match keeps flags
    [[nodiscard]] bool on() const noexcept { return flags_ != nullptr; }

    /// @param slot a unit slot
    /// @return true when the factory queues each unit it finishes again
    [[nodiscard]] bool repeating(std::size_t slot) const noexcept { return has(slot, repeat_bit); }

    /// @param slot a unit slot
    /// @return true when the factory's production is held
    [[nodiscard]] bool paused(std::size_t slot) const noexcept { return has(slot, pause_bit); }

    /// @param slot a unit slot
    /// @return true when a paused factory with an empty queue was left open
    [[nodiscard]] bool kept_open(std::size_t slot) const noexcept { return has(slot, open_bit); }

    /// Turns Repeat on or off.
    ///
    /// @param slot a unit slot
    /// @param enabled whether it is on
    void set_repeating(std::size_t slot, bool enabled) noexcept { set(slot, repeat_bit, enabled); }

    /// Turns Pause on or off.
    ///
    /// @param slot a unit slot
    /// @param enabled whether it is on
    void set_paused(std::size_t slot, bool enabled) noexcept { set(slot, pause_bit, enabled); }

    /// Notes that a paused factory with an empty queue was left open.
    ///
    /// @param slot a unit slot
    /// @param open whether it was
    void set_kept_open(std::size_t slot, bool open) noexcept { set(slot, open_bit, open); }

    /// Turns a slot's flags off, as when its unit dies or changes hands.
    ///
    /// @param slot a unit slot
    void clear(std::size_t slot) noexcept {
        if (on() && slot < count_)
            flags_[slot] = 0;
    }

  private:

    static constexpr uint8_t repeat_bit = 1U << 0;
    static constexpr uint8_t pause_bit = 1U << 1;
    static constexpr uint8_t open_bit = 1U << 2;

    /// @return true when a slot has a flag
    [[nodiscard]] bool has(std::size_t slot, uint8_t bit) const noexcept {
        return on() && slot < count_ && (flags_[slot] & bit) != 0;
    }

    /// Sets or clears a slot's flag. A match without flags takes none.
    void set(std::size_t slot, uint8_t bit, bool enabled) noexcept;

    std::unique_ptr<uint8_t[]> flags_{};
    std::size_t count_{};
};

/// What a press of Repeat or Pause does to the factories it covers.
///
/// @param covered how many of the player's selected factories there are
/// @param lit how many of them have the control on
/// @return true to turn it on for all, false to turn it off: off only when all had it on
[[nodiscard]] constexpr bool press_turns_on(std::size_t covered, std::size_t lit) noexcept {
    return lit < covered;
}

} // namespace oa::sim::factory_controls
