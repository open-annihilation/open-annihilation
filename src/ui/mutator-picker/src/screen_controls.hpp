// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The control numbers the mutator picker's screen has beside the ones both
// pickers have. Private to the module. The names a journey presses are
// screen.hpp's.
#pragma once

#include "oa/ui/kit/layout.hpp"
#include "oa/ui/picker_screen/state.hpp"

namespace oa::ui::mutator_picker::controls {

using namespace picker_screen::controls;

/// Compact's filter drop-down.
inline constexpr kit::ControlId filter = first_own;
/// The All pill.
inline constexpr kit::ControlId filter_all = first_own + 1;
/// The Installed pill.
inline constexpr kit::ControlId filter_installed = first_own + 2;
/// The Downloads pill.
inline constexpr kit::ControlId filter_downloads = first_own + 3;
/// TAGS.
inline constexpr kit::ControlId tags = first_own + 4;
/// The search field.
inline constexpr kit::ControlId search = first_own + 5;
/// ▲ UP.
inline constexpr kit::ControlId up = first_own + 6;
/// ▼ DOWN.
inline constexpr kit::ControlId down = first_own + 7;
/// Read-only's CLOSE.
inline constexpr kit::ControlId done = first_own + 8;
/// The verdict label.
inline constexpr kit::ControlId verdict_label = first_own + 9;
/// The clash mode, on a mutator that brings units or weapons.
inline constexpr kit::ControlId clash = first_own + 10;
/// The filter pills, one Tab stop. Its parts are the three pills.
inline constexpr kit::ControlId filters_group = first_own + 11;
/// The tag pills, one Tab stop. Tags, the overflow menu, stays its own stop.
inline constexpr kit::ControlId tags_group = first_own + 12;

/// The first row's drag handle.
inline constexpr kit::ControlId first_grip = after_rows;
/// The first row's switch.
inline constexpr kit::ControlId first_switch = 3000;
/// The first tag pill, for a tag that fits on the filter row.
inline constexpr kit::ControlId first_tag_pill = after_options;

} // namespace oa::ui::mutator_picker::controls
