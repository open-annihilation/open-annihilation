// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kit tone set for the game the shell is showing. The kit does not look
// at which game is in play: the shell tells it, from a game record the shell
// already holds. The set names name which game's look a set is. No game is
// the picker, drawn before a game is chosen.
#pragma once

#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/kit/theme.hpp"

namespace oa::app {

/// The tone set `game` draws in.
///
/// Total Annihilation's record selects that set, and Kingdoms' record
/// selects Kingdoms. No game, and a record that is neither, selects the
/// neutral set the picker draws before a game is chosen.
///
/// @param game the shell's record, or null for the picker
/// @return the set
[[nodiscard]] oa::ui::kit::ToneSet tone_set_for(const oa::platform::GameIdentity* game) noexcept;

/// Selects the kit's tone set for `game`.
///
/// @param game the shell's record, or null for the picker
void select_tone_set(const oa::platform::GameIdentity* game) noexcept;

} // namespace oa::app
