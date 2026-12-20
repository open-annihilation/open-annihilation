// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The process stream before any seed: it starts from 1, so its first draws
// are those of the stream seeded 1.
#include "oa/base/rand15.hpp"

#include "oa/test/check.hpp"

#include <cstddef>

// Reference cases, generated: set whrqqwytxk, 4 cases. Do not edit by hand.
enum CrtRandomBuffer : int8_t { crt_random_state };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrtRandomRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrtRandomCase {
    const char* name{};
    uint32_t state_seed{};
    int32_t result{};
    /// Index into crt_random_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into crt_random_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CrtRandomCase crt_random_cases[] = {
    {"seed 1", 1u, 41, 0, 3, 0, 1},
    {"seed 0", 0u, 38, 3, 3, 1, 1},
    {"seed max", 4294967295u, 35, 6, 4, 2, 1},
    {"seed 12345", 12345u, 7584, 10, 4, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CrtRandomChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CrtRandomChange crt_random_changes[] = {
    {crt_random_state, 20, 0xc0},
    {crt_random_state, 21, 0xe2},
    {crt_random_state, 22, 0x29},
    {crt_random_state, 20, 0xc3},
    {crt_random_state, 21, 0x9e},
    {crt_random_state, 22, 0x26},
    {crt_random_state, 20, 0xc6},
    {crt_random_state, 21, 0x5a},
    {crt_random_state, 22, 0x23},
    {crt_random_state, 23, 0x00},
    {crt_random_state, 20, 0x18},
    {crt_random_state, 21, 0x32},
    {crt_random_state, 22, 0xa0},
    {crt_random_state, 23, 0x9d},
};

enum CrtRandomCalled : uint8_t { crt_random_calls_thread_data };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CrtRandomCall {
    CrtRandomCalled called{};
    uint8_t argument_count{};
    CrtRandomRef arguments[1]{};
    CrtRandomRef result{};
};

inline constexpr CrtRandomCall crt_random_calls[] = {
    {crt_random_calls_thread_data, 0, {}, {crt_random_state, 0}},
    {crt_random_calls_thread_data, 0, {}, {crt_random_state, 0}},
    {crt_random_calls_thread_data, 0, {}, {crt_random_state, 0}},
    {crt_random_calls_thread_data, 0, {}, {crt_random_state, 0}},
};
// End of reference cases whrqqwytxk.

int main() {
    namespace rand15 = oa::base::rand15;
    OA_CHECK(rand15::rand15() == 41);
    OA_CHECK(rand15::rand15() == 18467);
    rand15::rand15_seed(1);
    OA_CHECK(rand15::rand15_source(nullptr) == 41);

    uint32_t state = 1;
    OA_CHECK(rand15::step(state) == 2745024u);
    OA_CHECK(state == 2745024u);
    OA_CHECK(rand15::step(state) == 3357800067u);
    OA_CHECK(state == 3357800067u);

    uint32_t drawn_state = 1;
    OA_CHECK(rand15::draw15(drawn_state) == 41);
    OA_CHECK(drawn_state == 2745024u);
    OA_CHECK(rand15::draw15(drawn_state) == 18467);
    OA_CHECK(drawn_state == 3357800067u);
    OA_CHECK(rand15::draw15(drawn_state) == 6334);

    for (const CrtRandomCase& recorded : crt_random_cases) {
        OA_CHECK(recorded.call_count == 1);
        OA_CHECK(crt_random_calls[recorded.first_call].called == crt_random_calls_thread_data);
        OA_CHECK(crt_random_calls[recorded.first_call].argument_count == 0);
        uint32_t recorded_state = recorded.state_seed;
        OA_CHECK(rand15::draw15(recorded_state) == recorded.result);
        uint32_t expected_state = recorded.state_seed;
        for (uint32_t index = 0; index < recorded.change_count; ++index) {
            const CrtRandomChange& change = crt_random_changes[recorded.first_change + index];
            OA_CHECK(change.buffer == crt_random_state);
            const uint32_t byte_index = change.offset - 20u;
            expected_state = (expected_state & ~(0xffu << (byte_index * 8u))) |
                             (static_cast<uint32_t>(change.value) << (byte_index * 8u));
        }
        OA_CHECK(recorded_state == expected_state);
        uint32_t stepped_state = recorded.state_seed;
        OA_CHECK(rand15::step(stepped_state) == expected_state);
        OA_CHECK(stepped_state == expected_state);
    }
    return oa::test::check_exit_status();
}
