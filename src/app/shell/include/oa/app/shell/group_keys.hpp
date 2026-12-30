// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether a group's key moves the view onto that group. Both games ask
// this: a double press counts only when both presses are of the same group,
// a third press starts again, and every press moves the view only when that
// group is already exactly the selection. The time is Accessibility's
// Double press. Zero means 500 ms, which is the time kept when the system
// has not named one.
#pragma once

#include "oa/ui/engine_settings.hpp"

#include <cstdint>

namespace oa::app {

/// Whether recalling a group also moves the view onto it.
enum class GroupViewMove : uint8_t {
    /// only when the group is already exactly the selection
    when_selected,
    never,  ///< the view stays where it is
    always, ///< the view moves onto the group's centre
};

/// The previous group-key press, so the next one can be told from it.
struct GroupKeyMemory {
    int squad{};        ///< the group of the previous press, or 0 when none
    uint64_t time_ms{}; ///< when that press arrived, in milliseconds
};

/// Decides whether this press of a group's key moves the view.
///
/// Never never does. Every press does only when the group is already exactly
/// the selection, however long after the last press. A double press does on
/// the second of two presses of the same group within `double_press_ms`
/// (500 when that is 0), and the press after that second one starts again.
/// A press of a different group within the time does not move the view.
///
/// @param mode what the player chose
/// @param squad the group, as the game numbers it
/// @param now_ms the time of this press, in milliseconds
/// @param double_press_ms Accessibility's Double press, or 0 for 500 ms
/// @param[in,out] memory the previous press; written with this one
/// @return the move for this press
[[nodiscard]] inline GroupViewMove decide_group_view_move(
    oa::ui::engine_settings::GroupKeysCentre mode,
    int squad,
    uint64_t now_ms,
    uint32_t double_press_ms,
    GroupKeyMemory& memory
) noexcept {
    using Centre = oa::ui::engine_settings::GroupKeysCentre;
    switch (mode) {
    case Centre::never:
        memory = {};
        return GroupViewMove::never;
    case Centre::every_press:
        memory = {};
        return GroupViewMove::when_selected;
    case Centre::double_press:
        break;
    }
    const uint32_t within_ms = double_press_ms == 0 ? 500 : double_press_ms;
    const bool second =
        memory.squad == squad && now_ms >= memory.time_ms && now_ms - memory.time_ms <= within_ms;
    memory.squad = second ? 0 : squad;
    memory.time_ms = now_ms;
    return second ? GroupViewMove::always : GroupViewMove::never;
}

/// Tells whether the view moves for this recall.
///
/// Always moves. When the group is already exactly the selection, a
/// when_selected move does too. Never does not.
///
/// @param move what decide_group_view_move returned
/// @param already_selected the selection was already exactly the group
/// @return true when the view moves onto the group
[[nodiscard]] inline bool group_view_moves(GroupViewMove move, bool already_selected) noexcept {
    switch (move) {
    case GroupViewMove::always:
        return true;
    case GroupViewMove::when_selected:
        return already_selected;
    case GroupViewMove::never:
        return false;
    }
    return false;
}

} // namespace oa::app
