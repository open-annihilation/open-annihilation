// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pace of the display clock while a match is stepped without a window. A
// hovering unit bobs and tilts by this clock, so the pace decides where it aims.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;

struct Reading {
    uint32_t tick{};
    uint32_t clock{};
};

/// The clock the game reads during these ticks on a machine that keeps up.
constexpr Reading readings[]{
    {0, 2},
    {1, 2},
    {2, 2},
    {3, 4},
    {4, 4},
    {5, 6},
    {6, 6},
    {17353, 17354},
    {17354, 17354},
    {54000, 54000},
};

void test_the_clock_moves_two_for_each_picture_of_two_ticks() {
    oa::AssetStore artwork{std::filesystem::path{"."}};
    const auto state = std::make_unique<MatchState>();
    const auto match = std::make_unique<match_calls::Setup>(artwork, *state);
    match->clock.lock_step = 1;
    // The last picture of an odd count of ticks holds one tick, not two.
    for (const int32_t ticks_in_picture : {2, 1}) {
        match->clock.lock_ratio = ticks_in_picture;
        for (const auto& reading : readings) {
            match->game.sim_tick = reading.tick;
            match->sampled = reading.tick;
            OA_CHECK(match_calls::display_clock(*match) == reading.clock);
        }
    }
}

} // namespace

int main() {
    test_the_clock_moves_two_for_each_picture_of_two_ticks();
    return oa::test::check_exit_status();
}
