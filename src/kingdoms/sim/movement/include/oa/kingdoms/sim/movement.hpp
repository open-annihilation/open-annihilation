// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How Kingdoms units move. Flying footprints and path grids are declared in
// their own headers. Path slots, squad size and carry links are not called
// from here.
#pragma once

#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/flyers.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/movement/path_search.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/movement/vtol_goal.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::movement {

/// Names of the movement routines declared here that have no body yet.
///
/// @return those names, in declaration order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::movement
