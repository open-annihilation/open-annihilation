// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start: calls the four parts that bind a match to the simulation, in order.

#include "match_setup.hpp"

#include "oa/formats/tnt.hpp"

namespace oa::kingdoms::app {

namespace match_calls {

void bind_start(Setup& setup, const formats::tnt::KingdomsMap& map) {
    bind_world(setup, map);
    bind_services(setup);
    bind_terrain(setup);
    bind_session(setup);
}

} // namespace match_calls

} // namespace oa::kingdoms::app
