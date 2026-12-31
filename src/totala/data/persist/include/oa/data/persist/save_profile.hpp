// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ModProfile account, which both games' saves write (oa/data/saves/save_profile.hpp),
// under the names the rest of this game's save code uses.
#pragma once

#include "oa/data/persist/hapibank.hpp"
#include "oa/data/saves/save_profile.hpp"

namespace oa::data::persist {

namespace profile_key = saves::profile_key;
using saves::save_read_profile;
using saves::save_read_rule_state;
using saves::save_write_profile;
using saves::SavedProfile;
using saves::SavedRuleState;

} // namespace oa::data::persist
