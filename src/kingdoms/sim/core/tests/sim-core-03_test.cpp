// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named clock routines have no body yet. The autostop reseed is the
// value the shared seeder takes when that switch is set.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using std::string_view;

constexpr string_view k_tick[] = {
    "sim_read_autostop",
    "sim_prepare_tick",
    "sim_tick",
    "sim_pump_frame",
    "sim_start_match",
    "sim_time_match_load",
};

constexpr uint32_t k_seed_mask = 0x66e29572;

void check_seed() {
    using oa::kingdoms::sim::core::tick::autostop_seed;
    std::printf("autostop_seed %u\n", autostop_seed);
    OA_CHECK(autostop_seed == 1234);
    uint32_t cleared = 0;
    oa::base::game_math::seed_random(cleared, 0);
    OA_CHECK(cleared == (k_seed_mask | 1u));
    uint32_t seeded = 0;
    oa::base::game_math::seed_random(seeded, autostop_seed);
    OA_CHECK(seeded == ((autostop_seed ^ k_seed_mask) | 1u));
    const uint32_t held = seeded;
    OA_CHECK(oa::base::game_math::random_bounded(seeded, 1) == 0);
    OA_CHECK(seeded == held);
    OA_CHECK(oa::base::game_math::random_bounded(seeded, 0) == 0);
    OA_CHECK(seeded == held);
}

} // namespace

void check_match_tick() {
    const auto names = oa::kingdoms::sim::core::tick::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_tick / sizeof k_tick[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_tick / sizeof k_tick[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_tick[i]);
    }
    check_seed();
}
