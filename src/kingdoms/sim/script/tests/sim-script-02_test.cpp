// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The machine group declares no routine. Sixteen threads, and eight
// instructions that are not implemented here.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/test/check.hpp"

#include <cstdio>

void check_machine() {
    using namespace oa::kingdoms::sim::script::machine;
    const uint32_t codes[] = {
        piece_flag,
        shift_left,
        arithmetic_shift_right,
        signed_remainder,
        play_sound,
        mission_command,
        piece_string,
        piece_query,
    };
    std::printf("threads=%zu\n", thread_count);
    std::printf(
        "opcodes %08x %08x %08x %08x %08x %08x %08x %08x\n",
        piece_flag,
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
    OA_CHECK(piece_flag == 0x10009000U);
    OA_CHECK(shift_left == 0x10039000U);
    OA_CHECK(arithmetic_shift_right == 0x1003a000U);
    OA_CHECK(signed_remainder == 0x1003b000U);
    OA_CHECK(play_sound == 0x10072000U);
    OA_CHECK(mission_command == 0x10073000U);
    OA_CHECK(piece_string == 0x10074000U);
    OA_CHECK(piece_query == 0x10075000U);
    for (std::size_t i = 0; i < 8; ++i) {
        for (std::size_t j = i + 1; j < 8; ++j)
            OA_CHECK(codes[i] != codes[j]);
    }
}
