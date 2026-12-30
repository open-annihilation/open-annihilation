// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The control numbers the brain picker's screen has beside the ones both
// pickers have. Private to the module. The names a journey presses are
// screen.hpp's.
#pragma once

#include "oa/ui/kit/layout.hpp"
#include "oa/ui/picker_screen/state.hpp"

namespace oa::ui::brain_picker::controls {

using namespace picker_screen::controls;

/// The details' name, so a text-only pane still has a scroll clip.
inline constexpr kit::ControlId name_label = first_own;
/// The level strip.
inline constexpr kit::ControlId level = first_own + 1;
/// "Use for every computer seat".
inline constexpr kit::ControlId every_seat = first_own + 2;

} // namespace oa::ui::brain_picker::controls
