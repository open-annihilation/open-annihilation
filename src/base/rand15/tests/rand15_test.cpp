// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The process stream before any seed: it starts from 1, so its first draws
// are those of the stream seeded 1.
#include "oa/base/rand15.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/base/rand15/tests/cases/rand15_test.txt"
};
} // namespace

enum CrtRandomBuffer : int8_t { crt_random_state };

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

enum CrtRandomCalled : uint8_t { crt_random_calls_thread_data };

inline const auto& crt_random_cases = reference_file.cases<CrtRandomCase, 4>("crt_random");
inline const auto& crt_random_changes = reference_file.changes<14>("crt_random");
inline const auto& crt_random_calls = reference_file.calls<CrtRandomCalled, 1, 4>("crt_random");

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
            const oa::test::Change& change = crt_random_changes[recorded.first_change + index];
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
