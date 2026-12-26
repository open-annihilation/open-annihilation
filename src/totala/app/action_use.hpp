// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation does with an action of the registry.
#pragma once

#include "oa/ui/key_bindings/layout.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace oa::app {

/// Tells what this game does with an action. The system asks the program to
/// quit, the pointer alone scrolls at the window's edge, and no window or
/// question answers No, so no chord works those three.
///
/// @param action the action id
/// @return none for those three, and bound for every other action
[[nodiscard]] inline ui::key_bindings::ActionUse action_use(std::string_view action) {
    constexpr std::string_view unanswered[] = {"ui.quit", "camera.edge-scroll", "ui.screen-no"};
    return std::ranges::find(unanswered, action) != std::end(unanswered)
               ? ui::key_bindings::ActionUse::none
               : ui::key_bindings::ActionUse::bound;
}

} // namespace oa::app
