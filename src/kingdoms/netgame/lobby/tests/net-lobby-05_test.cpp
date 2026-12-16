// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle room host and readiness checks, colour requests and departure order.
#include "oa/kingdoms/netgame/lobby.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace lobby = netgame::lobby;
namespace records = netgame::records;

// Reference cases, generated: set xvxgmvswsh, 5 cases. Do not edit by hand.
enum ColourBuffer : int8_t { colour_players };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ColourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ColourCase {
    ColourRef seat{};
    int32_t wanted{};
    /// Index into colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ColourCase colour_cases[] = {
    {{colour_players, 0}, 0, 0, 1},
    {{colour_players, 2448}, 9, 1, 1},
    {{colour_players, 1088}, -1, 2, 1},
    {{colour_players, 272}, 256, 3, 1},
    {{colour_players, 2176}, 305419896, 4, 1},
};

enum ColourCalled : uint8_t { colour_calls_resolve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ColourCall {
    ColourCalled called{};
    uint8_t argument_count{};
    ColourRef arguments[2]{};
    ColourRef result{};
};

inline constexpr ColourCall colour_calls[] = {
    {colour_calls_resolve, 2, {{colour_players, 0}, {-1, 0}}, {-1, 0}},
    {colour_calls_resolve, 2, {{colour_players, 2448}, {-1, 9}}, {-1, 0}},
    {colour_calls_resolve, 2, {{colour_players, 1088}, {-1, 4294967295}}, {-1, 0}},
    {colour_calls_resolve, 2, {{colour_players, 272}, {-1, 256}}, {-1, 0}},
    {colour_calls_resolve, 2, {{colour_players, 2176}, {-1, 305419896}}, {-1, 0}},
};
// End of reference cases xvxgmvswsh.

// Reference cases, generated: set gvvgwyvsym, 6 cases. Do not edit by hand.
enum DepartureBuffer : int8_t { departure_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DepartureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DepartureCase {
    const char* name{};
    uint8_t game_send{};
    uint32_t game_first_used{};
    uint8_t game_first_status{};
    uint32_t game_first_id{};
    uint32_t game_middle_used{};
    uint8_t game_middle_status{};
    uint32_t game_middle_id{};
    uint32_t game_last_used{};
    uint8_t game_last_status{};
    uint32_t game_last_id{};
    uint32_t game_spare_used{};
    uint8_t game_spare_status{};
    uint32_t game_spare_id{};
    DepartureRef match{};
    /// Index into departure_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DepartureCase departure_cases[] = {
    {"disabled",
     0u,
     1u,
     1u,
     2271560481u,
     1u,
     2u,
     0u,
     1u,
     1u,
     4275878552u,
     1u,
     1u,
     42u,
     {departure_game, 0},
     0,
     0},
    {"other send bits",
     254u,
     1u,
     2u,
     2271560481u,
     1u,
     1u,
     0u,
     1u,
     2u,
     4275878552u,
     1u,
     2u,
     42u,
     {departure_game, 0},
     0,
     0},
    {"no local seats",
     1u,
     0u,
     1u,
     2271560481u,
     1u,
     3u,
     0u,
     1u,
     0u,
     4275878552u,
     1u,
     1u,
     42u,
     {departure_game, 0},
     0,
     1},
    {"both local roles",
     1u,
     256u,
     1u,
     2271560481u,
     1u,
     1u,
     0u,
     2147483648u,
     2u,
     4275878552u,
     1u,
     2u,
     42u,
     {departure_game, 0},
     1,
     4},
    {"mixed seats",
     129u,
     1u,
     2u,
     2271560481u,
     0u,
     2u,
     0u,
     1u,
     3u,
     4275878552u,
     1u,
     1u,
     42u,
     {departure_game, 0},
     5,
     2},
    {"last only",
     1u,
     1u,
     4u,
     2271560481u,
     1u,
     255u,
     0u,
     1u,
     1u,
     4275878552u,
     1u,
     1u,
     42u,
     {departure_game, 0},
     7,
     2},
};

enum DepartureCalled : uint8_t { departure_calls_drop, departure_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DepartureCall {
    DepartureCalled called{};
    uint8_t argument_count{};
    DepartureRef arguments[1]{};
    DepartureRef result{};
};

inline constexpr DepartureCall departure_calls[] = {
    {departure_calls_release, 0, {}, {-1, 0}},
    {departure_calls_drop, 1, {{-1, 2271560481}}, {-1, 0}},
    {departure_calls_drop, 1, {{-1, 0}}, {-1, 0}},
    {departure_calls_drop, 1, {{-1, 4275878552}}, {-1, 0}},
    {departure_calls_release, 0, {}, {-1, 0}},
    {departure_calls_drop, 1, {{-1, 2271560481}}, {-1, 0}},
    {departure_calls_release, 0, {}, {-1, 0}},
    {departure_calls_drop, 1, {{-1, 4275878552}}, {-1, 0}},
    {departure_calls_release, 0, {}, {-1, 0}},
};
// End of reference cases gvvgwyvsym.

// Reference cases, generated: set ggzxqzkzys, 6 cases. Do not edit by hand.
enum HostBuffer : int8_t { host_game, host_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostRef {
    int8_t buffer{};
    int64_t offset{};
};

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
    HostRef match{};
    uint8_t result{};
};

inline constexpr HostCase host_cases[] = {
    {"none", 0u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, {host_game, 0}, 10u},
    {"status required", 0u, 1u, 2u, 1u, 1u, 0u, 0u, 1u, {host_game, 0}, 10u},
    {"first wins", 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, {host_game, 0}, 0u},
    {"nonzero host", 1u, 2u, 3u, 1u, 0u, 128u, 1u, 1u, {host_game, 0}, 4u},
    {"last without occupancy", 0u, 0u, 255u, 1u, 1u, 1u, 2u, 1u, {host_game, 0}, 9u},
    {"first nonzero status", 4u, 1u, 1u, 1u, 32u, 1u, 1u, 1u, {host_game, 0}, 0u},
};
// End of reference cases ggzxqzkzys.

// Reference cases, generated: set mknxnrshyr, 20 cases. Do not edit by hand.
enum ReadinessBuffer : int8_t { readiness_game, readiness_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadinessRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadinessCase {
    const char* name{};
    uint16_t game_count{};
    uint32_t game_first_used{};
    uint8_t game_first_status{};
    uint32_t game_last_used{};
    uint8_t game_last_status{};
    uint8_t setup_first_options{};
    uint8_t setup_first_flags{};
    uint8_t setup_last_options{};
    uint8_t setup_last_flags{};
    ReadinessRef match{};
    uint8_t result{};
    /// Index into readiness_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadinessCase readiness_cases[] = {
    {"no remote", 9u, 0u, 3u, 1u, 1u, 0u, 1u, 32u, 0u, {readiness_game, 0}, 0u, 0, 1},
    {"all marked", 10u, 1u, 3u, 1u, 3u, 32u, 1u, 32u, 1u, {readiness_game, 0}, 0u, 1, 1},
    {"first empty", 9u, 0u, 3u, 1u, 3u, 0u, 1u, 32u, 1u, {readiness_game, 0}, 1u, 2, 1},
    {"last empty", 9u, 1u, 3u, 0u, 3u, 32u, 1u, 0u, 1u, {readiness_game, 0}, 1u, 3, 1},
    {"first missing flag", 10u, 1u, 2u, 1u, 3u, 32u, 254u, 32u, 1u, {readiness_game, 0}, 1u, 4, 1},
    {"last missing flag", 10u, 1u, 3u, 1u, 3u, 32u, 1u, 32u, 0u, {readiness_game, 0}, 1u, 5, 1},
    {"one player", 1u, 1u, 3u, 0u, 3u, 32u, 1u, 0u, 1u, {readiness_game, 0}, 0u, 6, 1},
    {"wide count", 257u, 1u, 3u, 0u, 3u, 32u, 1u, 0u, 1u, {readiness_game, 0}, 1u, 7, 1},
    {"zero count", 0u, 1u, 3u, 0u, 3u, 32u, 1u, 0u, 1u, {readiness_game, 0}, 1u, 8, 1},
    {"not ready 1", 10u, 256u, 1u, 1u, 3u, 223u, 0u, 32u, 1u, {readiness_game, 0}, 0u, 9, 1},
    {"ready 1", 10u, 256u, 1u, 1u, 3u, 32u, 0u, 32u, 1u, {readiness_game, 0}, 1u, 10, 1},
    {"not ready 2", 10u, 256u, 2u, 1u, 3u, 223u, 0u, 32u, 1u, {readiness_game, 0}, 0u, 11, 1},
    {"ready 2", 10u, 256u, 2u, 1u, 3u, 32u, 0u, 32u, 1u, {readiness_game, 0}, 1u, 12, 1},
    {"not ready 3", 10u, 256u, 3u, 1u, 3u, 223u, 0u, 32u, 1u, {readiness_game, 0}, 0u, 13, 1},
    {"ready 3", 10u, 256u, 3u, 1u, 3u, 32u, 0u, 32u, 1u, {readiness_game, 0}, 1u, 14, 1},
    {"later veto", 9u, 0u, 3u, 1u, 3u, 0u, 1u, 0u, 1u, {readiness_game, 0}, 0u, 15, 1},
    {"inactive unmarked", 10u, 1u, 3u, 1u, 0u, 32u, 1u, 0u, 0u, {readiness_game, 0}, 1u, 16, 1},
    {"other unmarked", 10u, 1u, 3u, 1u, 4u, 32u, 1u, 0u, 0u, {readiness_game, 0}, 1u, 17, 1},
    {"other marked", 10u, 1u, 3u, 1u, 4u, 32u, 1u, 0u, 1u, {readiness_game, 0}, 0u, 18, 1},
    {"other bits", 10u, 1u, 3u, 1u, 255u, 32u, 1u, 0u, 255u, {readiness_game, 0}, 0u, 19, 1},
};

enum ReadinessCalled : uint8_t { readiness_calls_count };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadinessCall {
    ReadinessCalled called{};
    uint8_t argument_count{};
    ReadinessRef arguments[1]{};
    ReadinessRef result{};
};

inline constexpr ReadinessCall readiness_calls[] = {
    {readiness_calls_count, 0, {}, {-1, 0}}, {readiness_calls_count, 0, {}, {-1, 2}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 1}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 2}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 1}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 1}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 1}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 2}},
    {readiness_calls_count, 0, {}, {-1, 2}}, {readiness_calls_count, 0, {}, {-1, 1}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 1}},
    {readiness_calls_count, 0, {}, {-1, 1}}, {readiness_calls_count, 0, {}, {-1, 1}},
};
// End of reference cases mknxnrshyr.

struct Room {
    KingdomsGame game{};
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    KingdomsPlayerInfo info[11]{};
    records::Session session{game, network, world, info, {}};
    std::vector<DepartureCall> calls{};
    int32_t peers{};
    unsigned counts{};

    /// Sets up the seat and the ready and open bits of its resolved setup.
    void set_seat(int slot, uint32_t used, uint8_t status, uint8_t options, uint8_t flags) {
        auto& seat = game.players[slot];
        seat.occupied = used;
        seat.status = status;
        std::memcpy(info[slot].block_after_unit_modulus_low, &options, sizeof options);
        info[slot].flags_hi = flags;
    }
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

/// Checks empty slots, readiness vetoes, the open mask and the full player count.
void check_readiness() {
    for (const auto& row : readiness_cases) {
        Room room;
        room.game.player_count = row.game_count;
        room.set_seat(
            0,
            row.game_first_used,
            row.game_first_status,
            row.setup_first_options,
            row.setup_first_flags
        );
        for (int i = 1; i < 9; ++i)
            room.set_seat(i, 1, 1, 32, 1);
        room.set_seat(
            9,
            row.game_last_used,
            row.game_last_status,
            row.setup_last_options,
            row.setup_last_flags
        );
        room.set_seat(10, 1, 2, 0, 0);

        lobby::SeatHooks hooks{};
        hooks.context = &room;
        hooks.count_remote = [](void* context) {
            auto& match = *static_cast<Room*>(context);
            ++match.counts;
            int32_t count = 0;
            for (const auto& player : std::span(match.game.players).first(10)) {
                if (player.occupied && player.status == 3)
                    ++count;
            }
            match.peers = count;
            return count;
        };
        const auto before = room.game;
        const auto setup = std::to_array(room.info);
        const bool result = lobby::net_report_empty_or_unflagged_seat(room.session, hooks);
        OA_CHECK(static_cast<uint8_t>(result) == row.result);
        OA_CHECK(room.counts == row.call_count);
        const auto& call = readiness_calls[row.first_call];
        OA_CHECK(call.called == readiness_calls_count);
        OA_CHECK(call.argument_count == 0);
        OA_CHECK(room.peers == call.result.offset);
        OA_CHECK(std::memcmp(&before, &room.game, sizeof before) == 0);
        OA_CHECK(std::memcmp(setup.data(), room.info, sizeof room.info) == 0);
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

/// Checks which ids leave and when the reporter shuts down.
void check_departure() {
    for (const auto& row : departure_cases) {
        Room room;
        room.game.send_enable = row.game_send;
        const auto set = [&](int slot, uint32_t used, uint8_t status, uint32_t id) {
            auto& seat = room.game.players[slot];
            seat.occupied = used;
            seat.status = status;
            seat.directplay_id = id;
        };
        set(0, row.game_first_used, row.game_first_status, row.game_first_id);
        set(4, row.game_middle_used, row.game_middle_status, row.game_middle_id);
        set(9, row.game_last_used, row.game_last_status, row.game_last_id);
        set(10, row.game_spare_used, row.game_spare_status, row.game_spare_id);
        room.session.hooks.context = &room;
        room.session.hooks.drop = [](void* context, uint32_t id) {
            static_cast<Room*>(context)->calls.push_back({departure_calls_drop, 1, {{-1, id}}});
        };
        lobby::SeatHooks hooks{};
        hooks.context = &room;
        hooks.release_report = [](void* context) {
            static_cast<Room*>(context)->calls.push_back({departure_calls_release});
        };
        const auto before = room.game;
        lobby::net_drop_live_seats_and_report(room.session, hooks);
        OA_CHECK(std::memcmp(&before, &room.game, sizeof before) == 0);
        OA_CHECK(room.calls.size() == row.call_count);
        for (size_t i = 0; i < row.call_count && i < room.calls.size(); ++i) {
            const auto& expected = departure_calls[row.first_call + i];
            const auto& actual = room.calls[i];
            OA_CHECK(actual.called == expected.called);
            OA_CHECK(actual.argument_count == expected.argument_count);
            if (expected.argument_count)
                OA_CHECK(actual.arguments[0].offset == expected.arguments[0].offset);
        }
    }
}

} // namespace

int main() {
    check_host();
    check_readiness();
    check_colour();
    check_departure();
    return oa::test::check_exit_status();
}
