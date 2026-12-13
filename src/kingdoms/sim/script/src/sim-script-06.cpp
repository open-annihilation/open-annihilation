// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loading a script file. This group adds no routine.

#include "oa/kingdoms/sim/script/program.hpp"

static_assert(oa::kingdoms::sim::script::program::script_version == 6);
static_assert(oa::kingdoms::sim::script::program::not_implemented_routines().empty());
