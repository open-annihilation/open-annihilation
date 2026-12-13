// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The machine group declares no routine. Sixteen threads, and seven
// instructions the shared stepper does not run.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/script_state.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"

#include <cstdio>

void check_machine() {
    using namespace oa::kingdoms::sim::script::machine;
    namespace opcode = oa::sim::script_vm::opcode;
    std::printf("threads=%zu\n", thread_count);
    std::printf(
        "opcodes %08x %08x %08x %08x %08x %08x %08x\n",
        shift_left,
        arithmetic_shift_right,
        signed_remainder,
        play_sound,
        mission_command,
        piece_string,
        piece_query
    );
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(thread_count == 16);
    OA_CHECK(oa::sim::script_vm::context_count == 8);
    OA_CHECK(thread_count != oa::sim::script_vm::context_count);
    OA_CHECK(oa::sim::script_state::layout::context_count == oa::sim::script_vm::context_count);
    const uint32_t extra[] = {
        shift_left,
        arithmetic_shift_right,
        signed_remainder,
        play_sound,
        mission_command,
        piece_string,
        piece_query,
    };
    const uint32_t shared[] = {
        opcode::bit_not,
        opcode::divide,
        opcode::explode,
        opcode::dont_shadow,
        opcode::get,
        opcode::set_unit_value,
    };
    OA_CHECK(shift_left == 0x10039000U);
    OA_CHECK(arithmetic_shift_right == 0x1003a000U);
    OA_CHECK(signed_remainder == 0x1003b000U);
    OA_CHECK(play_sound == 0x10072000U);
    OA_CHECK(mission_command == 0x10073000U);
    OA_CHECK(piece_string == 0x10074000U);
    OA_CHECK(piece_query == 0x10075000U);
    for (const uint32_t code : extra)
        for (const uint32_t known : shared)
            OA_CHECK(code != known);
}
