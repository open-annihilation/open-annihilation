// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The feature-animation pool. This unit adds no routine.

#include "oa/kingdoms/sim/features/pool.hpp"

namespace {

constexpr auto registered = oa::kingdoms::sim::features::pool_not_implemented;

} // namespace

static_assert(registered.empty());
