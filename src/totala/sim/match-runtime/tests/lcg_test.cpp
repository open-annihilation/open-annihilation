// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A match, its effects and its wind schedule all draw from one sequence.
#include "combat_fixture.hpp"
#include "oa/test/check.hpp"

#include <cstdint>

namespace {

/// Advances the expected 32-bit state and takes bits 16 through 30.
uint32_t draw(uint32_t& state) {
    state = state * 214013u + 2531011u;
    return (state >> 16) & 0x7fffu;
}

} // namespace

int main() {
    combat_fixture::Fixture fixture;
    auto& match = *fixture.match;
    const auto effects = match.effect_host();
    // Seed 1 after the explosion flash tables have drawn their noise.
    uint32_t state = 2365278119u;
    OA_CHECK(match.lcg_state() == state);
    uint32_t deadline = 0;
    for (int i = 0; i < 1000; ++i) {
        OA_CHECK(match.lcg_rand() == static_cast<int32_t>(draw(state)));
        OA_CHECK(match.lcg_state() == state);
        OA_CHECK(effects.lcg_rand(effects.context) == static_cast<int32_t>(draw(state)));
        OA_CHECK(match.lcg_state() == state);
        match.simulation().tick = deadline + 1;
        match.refresh_wind();
        deadline += (5 + draw(state) * 10 / 32768) * 30;
        OA_CHECK(match.state().game.wind_change_tick == deadline);
        OA_CHECK(match.lcg_state() == state);
    }
    return oa::test::check_exit_status();
}
