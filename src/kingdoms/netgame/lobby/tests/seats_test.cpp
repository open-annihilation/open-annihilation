// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle room host checks and colour requests.
#include "oa/kingdoms/netgame/lobby.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <cstring>

namespace {

using namespace oa::kingdoms;
namespace lobby = netgame::lobby;
namespace records = netgame::records;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/lobby/tests/cases/seats_test.txt"
};

enum ColourBuffer : int8_t { colour_players };

struct ColourCase {
    oa::test::Ref seat{};
    int32_t wanted{};
    /// Index into colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ColourCalled : uint8_t { colour_calls_resolve };

inline const auto& colour_cases = reference_file.cases<ColourCase, 5>("colour");
inline const auto& colour_calls = reference_file.calls<ColourCalled, 2, 5>("colour");

enum HostBuffer : int8_t { host_game, host_setup };

struct HostCase {
    const char* name{};
    uint8_t game_first{};
    uint8_t game_middle{};
    uint8_t game_last{};
    uint8_t game_spare{};
    uint8_t setup_first{};
    uint8_t setup_middle{};
    uint8_t setup_last{};
    uint8_t setup_spare{};
    oa::test::Ref match{};
    uint8_t result{};
};

inline const auto& host_cases = reference_file.cases<HostCase, 6>("host");

struct Room {
    KingdomsGame game{};
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    KingdomsPlayerInfo info[11]{};
    records::Session session{game, network, world, info, {}};
};

/// Checks that a nonzero status alone makes a seat eligible, even the last playing seat.
void check_host() {
    for (const auto& row : host_cases) {
        Room room;
        room.game.players[0].status = row.game_first;
        room.game.players[4].status = row.game_middle;
        room.game.players[9].status = row.game_last;
        room.game.players[10].status = row.game_spare;
        room.info[0].host = row.setup_first;
        room.info[4].host = row.setup_middle;
        room.info[9].host = row.setup_last;
        room.info[10].host = row.setup_spare;
        OA_CHECK(lobby::net_find_host_seat(room.session) == row.result);
    }
}

/// Checks that the same seat and all bits of the request reach the colour handler.
void check_colour() {
    struct Request {
        KingdomsPlayer players[10]{};
        KingdomsPlayer* seat{};
        uint32_t colour{};
        unsigned calls{};
    };

    for (const auto& row : colour_cases) {
        Request request{};
        records::SessionHooks hooks{};
        hooks.context = &request;
        hooks.colour = [](void* context, KingdomsPlayer& seat, int32_t wanted) {
            auto& seen = *static_cast<Request*>(context);
            ++seen.calls;
            seen.seat = &seat;
            seen.colour = static_cast<uint32_t>(wanted);
        };
        const auto before = std::to_array(request.players);
        auto& player = request.players[row.seat.offset / sizeof(KingdomsPlayer)];
        lobby::net_forward_player_colour(player, row.wanted, hooks);
        const auto& call = colour_calls[row.first_call];
        OA_CHECK(request.calls == row.call_count);
        OA_CHECK(call.called == colour_calls_resolve);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(
            request.seat == &request.players[call.arguments[0].offset / sizeof(KingdomsPlayer)]
        );
        OA_CHECK(request.colour == call.arguments[1].offset);
        OA_CHECK(std::memcmp(before.data(), request.players, sizeof request.players) == 0);
    }
}
} // namespace

int main() {
    check_host();
    check_colour();
    return oa::test::check_exit_status();
}
