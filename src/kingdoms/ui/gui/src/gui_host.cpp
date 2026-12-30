// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity labels and a console static load.

#include "oa/kingdoms/ui/gui.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr uint32_t moderate = 0;
constexpr uint32_t high = 1;
constexpr uint32_t maximum = 2;

/// Requires a service on the path that uses it.
template <class Function>
Function required(Function operation, const char* name) {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

/// Selects the sequence name for the activity level.
const char* activity_name(uint32_t level) {
    if (level == moderate) {
        return "Activity Mod";
    }
    if (level == high) {
        return "Activity High";
    }
    if (level == maximum) {
        return "Activity Maximum";
    }
    return nullptr;
}

} // namespace

uint8_t gui_label_activity_level(
    ActivityOwner& owner,
    uint32_t level,
    uint32_t step,
    const ActivityClip& clip,
    const ActivityHooks& hooks
) {
    const char* name = activity_name(level);
    if (name == nullptr) {
        return 0;
    }
    required(hooks.set_picture_name, "set picture name")(hooks.context, owner.picture, name);
    const KingdomsGafSequence* frames = nullptr;
    if (owner.picture.sequence != 0) {
        frames = required(hooks.frame_table, "frame table")(hooks.context, owner.picture.sequence);
    }
    const uint32_t count = frames == nullptr ? 0u : frames->frame_count;
    if (step == 0u || count == 0u) {
        not_implemented("activity frame");
    }
    const uint32_t index = (owner.clock / step) % count;
    required(hooks.select_frame, "select frame")(hooks.context, owner.picture, index);
    required(hooks.compose, "compose surface")(hooks.context, owner.compose, owner.picture, clip);
    return 1;
}

void gui_load_console_static(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
) {
    load_window_from_control(destination, source, hooks);
}

} // namespace oa::kingdoms::ui::gui
