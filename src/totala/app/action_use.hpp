// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation does with an action of the registry.
#pragma once

#include "oa/data/input_actions/actions.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace oa::app {

/// Tells what this game does with an action. The system asks the program to
/// quit, the pointer alone scrolls at the window's edge, and no window or
/// question answers No, so no chord works those three. Mouse look belongs to
/// the left-click interface: in the right-click one no button starts it.
/// Kingdoms' own commands are not this game's.
///
/// @param action the action id
/// @param scheme the pointer scheme the player uses
/// @return none for those, and bound for every other action
[[nodiscard]] inline ui::key_bindings::ActionUse
action_use(std::string_view action, ui::key_bindings::PointerScheme scheme) {
    if (action == "pointer.mouse-look" && scheme != ui::key_bindings::PointerScheme::left_click)
        return ui::key_bindings::ActionUse::none;
    const auto* entry = data::input_actions::find(action);
    if (entry != nullptr && data::input_actions::only_in_kingdoms(*entry))
        return ui::key_bindings::ActionUse::none;
    constexpr std::string_view unanswered[] = {"ui.quit", "camera.edge-scroll", "ui.screen-no"};
    return std::ranges::find(unanswered, action) != std::end(unanswered)
               ? ui::key_bindings::ActionUse::none
               : ui::key_bindings::ActionUse::bound;
}

} // namespace oa::app
