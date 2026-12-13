// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game bank container and the block codec. The engine's bank and
// block codec live in a module of the other game's tier today and have to
// move before this module can use them. This unit names the description
// every Kingdoms save carries. It declares no routine.
#pragma once

namespace oa::kingdoms::data::persist {

/// Description stored in every Kingdoms saved game.
inline constexpr const char* savegame_description = "Kingdoms Saved Game v1";

} // namespace oa::kingdoms::data::persist
