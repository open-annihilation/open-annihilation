// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script machine. This group adds no routine.

#include "oa/kingdoms/sim/script/machine.hpp"

static_assert(oa::kingdoms::sim::script::machine::thread_count == 16);
static_assert(oa::kingdoms::sim::script::machine::not_implemented_routines().empty());
static_assert(oa::kingdoms::sim::script::machine::piece_flag == 0x10009000U);
static_assert(oa::kingdoms::sim::script::machine::shift_left == 0x10039000U);
static_assert(oa::kingdoms::sim::script::machine::signed_remainder == 0x1003b000U);
