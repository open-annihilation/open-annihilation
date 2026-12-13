// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game bank container and the block codec. No routine is
// declared. The description every Kingdoms save carries is in the header.

#include "oa/kingdoms/data/persist/save-01.hpp"

namespace oa::kingdoms::data::persist {
static_assert(savegame_description[0] != '\0', "a save carries a description");
} // namespace oa::kingdoms::data::persist
