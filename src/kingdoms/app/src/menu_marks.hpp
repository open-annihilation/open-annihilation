// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Kingdoms' menus ask of the Open Annihilation buttons over them: the
// buttons themselves are every game's (oa/ui/game_switch/menu_marks.hpp), and
// the key a menu event presses on them is told here.
#pragma once

#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/ui/game_switch/menu_marks.hpp"
#include "oa/ui/kit/input.hpp"

#include <optional>

namespace oa::kingdoms::app {

/// The kit's key a menu event presses: a navigation key, or the gamepad
/// button that stands for one.
///
/// @param event the event
/// @param shift Shift is held, which turns Tab back
/// @return the key, or nothing for any other event
[[nodiscard]] std::optional<oa::ui::kit::Key> kit_key_of(const MenuEvent& event, bool shift);

/// The buttons of the menu on screen.
using MenuMarks = oa::ui::game_switch::MenuMarks;

} // namespace oa::kingdoms::app
