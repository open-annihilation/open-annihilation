// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission players, their scheduled attacks and gifts of mana.

#include "campaign.hpp"
#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string_view>
#include <vector>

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

// Reference cases, generated: set kqgtwtnwzm, 2 cases. Do not edit by hand.
enum ManaGiftBuffer : int8_t { mana_gift_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ManaGiftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ManaGiftCase {
    uint8_t giver{};
    uint8_t receiver{};
    /// Bit pattern.
    uint32_t amount{};
    uint8_t hops{};
    uint32_t game_local_id{};
    uint8_t game_local_status{};
    uint32_t game_peer_id{};
    uint8_t game_peer_status{};
    ManaGiftRef match{};
    /// Index into mana_gift_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ManaGiftCase mana_gift_cases[] = {
    {0u, 1u, 0x42480000u, 3u, 123u, 1u, 789u, 3u, {mana_gift_game, 0}, 0, 1},
    {0u, 1u, 0x41480000u, 2u, 789u, 1u, 123u, 3u, {mana_gift_game, 0}, 1, 1},
};

enum ManaGiftCalled : uint8_t { mana_gift_calls_directed };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ManaGiftCall {
    ManaGiftCalled called{};
    uint8_t argument_count{};
    ManaGiftRef arguments[4]{};
    ManaGiftRef result{};
};

inline constexpr ManaGiftCall mana_gift_calls[] = {
    {mana_gift_calls_directed, 4, {{-1, 123}, {-1, 789}, {-2, 0}, {-1, 6}}, {-1, 1}},
    {mana_gift_calls_directed, 4, {{-1, 789}, {-1, 123}, {-2, 0}, {-1, 6}}, {-1, 1}},
};
// End of reference cases kqgtwtnwzm.

/// Checks the match's own callbacks for a scheduled transfer and an overflow reply.
void test_mana_gifts() {
    constexpr uint8_t messages[][6] = {{0x28, 3, 0, 0, 0x48, 0x42}, {0x28, 2, 0, 0, 0x48, 0x41}};
    oa::AssetStore artwork{std::filesystem::path{"."}};
    auto state = std::make_unique<MatchState>();
    auto match = std::make_unique<match_calls::Setup>(artwork, *state);
    match_calls::bind_player_status(*match);
    const auto& status = match->status.hooks;
    const auto& events = match->session.hooks;
    OA_CHECK(status.give && events.share && match->commands.state.sharing.net_send_shared_resource);
    if (!status.give || !events.share || !match->commands.state.sharing.net_send_shared_resource)
        return;
    auto& link = state->delivery;

    struct Sent {
        uint32_t from{}, to{}, count{};
        std::vector<uint8_t> bytes{};
    };

    for (const auto& c : mana_gift_cases) {
        Sent sent{};
        link.hooks.context = &sent;
        link.hooks.directed =
            [](void* context, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
                auto& packet = *static_cast<Sent*>(context);
                packet.from = from;
                packet.to = to;
                ++packet.count;
                packet.bytes.assign(bytes.begin(), bytes.end());
                return 1u;
            };
        auto& giver = state->game.players[c.giver];
        auto& peer = state->game.players[c.receiver];
        giver.occupied = peer.occupied = 1;
        giver.index = c.giver;
        giver.status = c.game_local_status;
        giver.directplay_id = c.game_local_id;
        giver.float_object = 1;
        peer.index = c.receiver;
        peer.status = c.game_peer_status;
        peer.directplay_id = c.game_peer_id;
        const float amount = std::bit_cast<float>(c.amount);
        match->pools[0].level = amount;
        if (c.hops == 3)
            status.give(status.context, giver, peer, amount);
        else
            events.share(match.get(), c.giver, c.receiver, amount, c.hops);
        const auto& call = mana_gift_calls[c.first_call];
        OA_CHECK(sent.count == c.call_count);
        OA_CHECK(sent.from == call.arguments[0].offset);
        OA_CHECK(sent.to == call.arguments[1].offset);
        OA_CHECK(sent.bytes.size() == static_cast<size_t>(call.arguments[3].offset));
        OA_CHECK(std::ranges::equal(sent.bytes, messages[c.first_call]));
    }
}

} // namespace

int main() {
    test_a_row_sets_the_time_of_the_mass_attack();
    test_mana_gifts();
    return oa::test::check_exit_status();
}
