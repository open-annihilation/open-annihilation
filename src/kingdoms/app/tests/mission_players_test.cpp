// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player rows of a mission file, as far as the computer players act on them.

#include "campaign.hpp"
#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;

/// A row's mass attack is a time in seconds. In the original, a mission whose
/// row says 100 has its computer player's waiting soldiers join the attack
/// when tick 3,000 has passed. The words of a row match in any case.
void test_a_row_sets_the_time_of_the_mass_attack() {
    constexpr std::string_view mission = R"([GlobalHeader]
{
    Player1=logo 3 aramon;
    Player2=strategic opponent logo 6 creon massattack 100;
    Player3=strategic opponent logo 1 taros MassAttack 900;
    Player4=strategic opponent logo 2 zhon;
    [Map Data]
    {
    }
}
)";
    constexpr uint32_t expected[]{0, 3000, 27000, 0};
    oa::AssetStore artwork{std::filesystem::path{"."}};
    auto state = std::make_unique<MatchState>();
    auto match = std::make_unique<match_calls::Setup>(artwork, *state);
    const Campaign story(artwork, match->game);
    std::ostringstream log;
    OA_CHECK(match_calls::read_chapter(*match, story, mission, log).empty());
    for (size_t seat = 0; seat < std::size(expected); ++seat) {
        OA_CHECK(match->selected.seats[seat].mass_attack_tick == expected[seat]);
        auto& player = match->game.players[seat];
        player.index = static_cast<uint8_t>(seat);
        player.squads = 1u + static_cast<oa_ref32>(seat * sizeof match->squads[seat]);
        (void)match_calls::start_orders(match.get(), player);
        OA_CHECK(match->ai_hooks[seat].formation_ready_tick == expected[seat]);
    }
}

} // namespace

int main() {
    test_a_row_sets_the_time_of_the_mass_attack();
    return oa::test::check_exit_status();
}
