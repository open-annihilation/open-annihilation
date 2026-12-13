// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The piece group declares no routine. Bit 3 of a piece flag is a shadow.
// The shared stepper has the call and the shared host ignores it.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"

#include <cstdio>

void check_pieces() {
    using namespace oa::kingdoms::sim::script::pieces;
    std::printf("shadow_bit=%u\n", shadow_bit);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(shadow_bit == 3);
    OA_CHECK((1U << shadow_bit) == 8U);
    OA_CHECK(oa::sim::script_vm::opcode::dont_shadow == 0x1000a000U);
}
