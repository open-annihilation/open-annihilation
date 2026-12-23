// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Mutators account of a savegame. The writer is the shared one, so both
// games store the loadout the same way. These names are that writer.
#pragma once

#include "oa/data/saves/save_mutators.hpp"

namespace oa::data::persist {

using oa::data::saves::save_mutators_most_bytes;
using oa::data::saves::save_read_mutators;
using oa::data::saves::save_write_mutators;

namespace mutators_key = oa::data::saves::mutators_key;

} // namespace oa::data::persist
