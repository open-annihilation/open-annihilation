// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The colour table, assignment to a seat and delivery to the appropriate peer.
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <span>

namespace {
using namespace oa::kingdoms;
namespace lobby = netgame::lobby;
namespace records = netgame::records;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/lobby/tests/cases/colours_test.txt"
};

enum AllocateColourBuffer : int8_t { allocate_colour_seat };

struct AllocateColourCase {
    const char* name{};
    oa::test::Ref target{};
    int32_t choice{};
    uint8_t seat_index{};
    uint8_t owner0{};
    uint8_t owner1{};
    uint8_t owner2{};
    uint8_t owner3{};
    uint8_t owner4{};
    uint8_t owner5{};
    uint8_t owner6{};
    uint8_t owner7{};
    uint8_t owner8{};
    uint8_t owner9{};
    int32_t result{};
    bool owner0_written{};
    uint8_t owner0_after{};
    bool owner1_written{};
    uint8_t owner1_after{};
    bool owner2_written{};
    uint8_t owner2_after{};
    bool owner3_written{};
    uint8_t owner3_after{};
    bool owner4_written{};
    uint8_t owner4_after{};
    bool owner5_written{};
    uint8_t owner5_after{};
    bool owner6_written{};
    uint8_t owner6_after{};
    bool owner7_written{};
    uint8_t owner7_after{};
    bool owner8_written{};
    uint8_t owner8_after{};
    bool owner9_written{};
    uint8_t owner9_after{};
};

inline const auto& allocate_colour_cases =
    reference_file.cases<AllocateColourCase, 12>("allocate_colour");

enum ReleaseColourBuffer : int8_t { release_colour_seat };

struct ReleaseColourCase {
    const char* name{};
    oa::test::Ref target{};
    uint8_t seat_index{};
    uint8_t owner0{};
    uint8_t owner1{};
    uint8_t owner2{};
    uint8_t owner3{};
    uint8_t owner4{};
    uint8_t owner5{};
    uint8_t owner6{};
    uint8_t owner7{};
    uint8_t owner8{};
    uint8_t owner9{};
    bool owner0_written{};
    uint8_t owner0_after{};
    bool owner1_written{};
    uint8_t owner1_after{};
    bool owner2_written{};
    uint8_t owner2_after{};
    bool owner3_written{};
    uint8_t owner3_after{};
    bool owner4_written{};
    uint8_t owner4_after{};
    bool owner5_written{};
    uint8_t owner5_after{};
    bool owner6_written{};
    uint8_t owner6_after{};
    bool owner7_written{};
    uint8_t owner7_after{};
    bool owner8_written{};
    uint8_t owner8_after{};
    bool owner9_written{};
    uint8_t owner9_after{};
};

inline const auto& release_colour_cases =
    reference_file.cases<ReleaseColourCase, 12>("release_colour");

enum ResolveColourBuffer : int8_t {
    resolve_colour_game,
    resolve_colour_info,
    resolve_colour_seat,
    resolve_colour_data
};

struct ResolveColourCase {
    const char* name{};
    oa::test::Ref target{};
    int32_t choice{};
    uint8_t game_local{};
    oa::test::Ref game_info{};
    uint8_t info_host{};
    uint8_t seat_index{};
    uint32_t seat_used{};
    uint8_t seat_status{};
    uint32_t seat_id{};
    oa::test::Ref seat_info{};
    uint8_t data_colour{};
    oa::test::Ref match{};
    uint8_t owner0{};
    uint8_t owner1{};
    uint8_t owner2{};
    uint8_t owner3{};
    uint8_t owner4{};
    uint8_t owner5{};
    uint8_t owner6{};
    uint8_t owner7{};
    uint8_t owner8{};
    uint8_t owner9{};
    bool owner0_written{};
    uint8_t owner0_after{};
    bool owner1_written{};
    uint8_t owner1_after{};
    bool owner2_written{};
    uint8_t owner2_after{};
    bool owner3_written{};
    uint8_t owner3_after{};
    bool owner4_written{};
    uint8_t owner4_after{};
    bool owner5_written{};
    uint8_t owner5_after{};
    bool owner6_written{};
    uint8_t owner6_after{};
    bool owner7_written{};
    uint8_t owner7_after{};
    bool owner8_written{};
    uint8_t owner8_after{};
    bool owner9_written{};
    uint8_t owner9_after{};
    /// Index into resolve_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into resolve_colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ResolveColourCalled : uint8_t {
    resolve_colour_calls_request,
    resolve_colour_calls_send,
    resolve_colour_calls_setup
};

inline const auto& resolve_colour_cases =
    reference_file.cases<ResolveColourCase, 7>("resolve_colour");
inline const auto& resolve_colour_changes = reference_file.changes<2>("resolve_colour");
inline const auto& resolve_colour_calls =
    reference_file.calls<ResolveColourCalled, 2, 7>("resolve_colour");

template <class Row>
lobby::ColourOwners before(const Row& r) {
    return {
        r.owner0,
        r.owner1,
        r.owner2,
        r.owner3,
        r.owner4,
        r.owner5,
        r.owner6,
        r.owner7,
        r.owner8,
        r.owner9
    };
}

template <class Row>
lobby::ColourOwners after(const Row& r) {
    return {
        r.owner0_written ? r.owner0_after : r.owner0,
        r.owner1_written ? r.owner1_after : r.owner1,
        r.owner2_written ? r.owner2_after : r.owner2,
        r.owner3_written ? r.owner3_after : r.owner3,
        r.owner4_written ? r.owner4_after : r.owner4,
        r.owner5_written ? r.owner5_after : r.owner5,
        r.owner6_written ? r.owner6_after : r.owner6,
        r.owner7_written ? r.owner7_after : r.owner7,
        r.owner8_written ? r.owner8_after : r.owner8,
        r.owner9_written ? r.owner9_after : r.owner9
    };
}

struct Peer {
    KingdomsGame game{};
    KingdomsNetSession network{};
    std::array<KingdomsPlayerInfo, 11> info{};
    sim::core::units::UnitEnv world{.game = &game};
    std::array<uint8_t, 256> packet{};
    records::RecordSession delivery{game};
    records::Session match{game, network, world, info, packet};
    uint32_t count{}, sender{}, destination{};
    std::array<uint8_t, 157> bytes{};
    size_t length{};

    uint32_t send(uint32_t from, uint32_t to, std::span<const uint8_t> message) {
        ++count;
        sender = from;
        destination = to;
        length = message.size();
        OA_CHECK(length <= bytes.size());
        if (length <= bytes.size())
            std::memcpy(bytes.data(), message.data(), length);
        return 1;
    }
};

void resolve(const ResolveColourCase& row) {
    auto p = std::make_unique<Peer>();
    auto& game = p->game;
    game.send_enable = OA_KINGDOMS_SEND_ENABLE;
    game.local_seat = row.game_local;
    p->info[row.game_local].host = row.info_host;
    auto& seat = game.players[row.seat_index];
    seat.occupied = row.seat_used;
    seat.status = row.seat_status;
    seat.directplay_id = row.seat_id;
    seat.index = row.seat_index;
    seat.group = 1;
    auto& data = p->info[row.seat_index];
    data.colour = row.data_colour;
    auto expected = data;
    for (const auto& change :
         std::span(resolve_colour_changes).subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == resolve_colour_data);
        std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
            static_cast<std::byte>(change.value);
    }
    // Supply a receiver for the real setup sender, and a local id for replies.
    auto& receiver = game.players[8];
    receiver.status = 3;
    receiver.index = 8;
    receiver.occupied = 1;
    receiver.directplay_id = 64;
    receiver.group = 2;
    game.players[0].status = 1;
    game.players[0].directplay_id = 42;
    auto& delivery = p->delivery;
    delivery.queued = true;
    delivery.hooks.context = p.get();
    delivery.hooks.directed = [](
                                  void* ctx, uint32_t from, uint32_t to, std::span<const uint8_t> b
                              ) { return static_cast<Peer*>(ctx)->send(from, to, b); };
    delivery.hooks.enqueue = [](void* ctx, uint32_t from, std::span<const uint8_t> b) {
        return static_cast<Peer*>(ctx)->send(from, 0, b);
    };
    p->match.hooks.context = p.get();
    p->match.hooks.direct =
        [](void* ctx, uint32_t from, uint32_t to, std::span<const uint8_t> b, records::Delivery) {
            return static_cast<Peer*>(ctx)->send(from, to, b);
        };
    auto owners = before(row);
    lobby::net_resolve_player_colour(owners, p->match, delivery, seat, row.choice);
    OA_CHECK(owners == after(row));
    OA_CHECK(std::memcmp(&data, &expected, sizeof data) == 0);
    OA_CHECK(p->count == row.call_count);
    for (const auto& call :
         std::span(resolve_colour_calls).subspan(row.first_call, row.call_count)) {
        switch (call.called) {
        case resolve_colour_calls_setup:
            OA_CHECK(p->sender == row.seat_id && p->destination == 64);
            OA_CHECK(p->length == 157 && p->bytes[0] == 0x1e);
            OA_CHECK(std::memcmp(p->bytes.data() + 1, &expected, sizeof expected) == 0);
            break;
        case resolve_colour_calls_send:
            OA_CHECK(call.arguments[0].buffer == resolve_colour_seat);
            OA_CHECK(p->sender == 42);
            OA_CHECK(p->destination == (row.seat_status ? row.seat_id : UINT32_MAX));
            OA_CHECK(p->length == 2 && p->bytes[0] == 0x17);
            OA_CHECK(p->bytes[1] == call.arguments[1].offset);
            break;
        case resolve_colour_calls_request:
            OA_CHECK(p->sender == call.arguments[0].offset && p->destination == 0);
            OA_CHECK(p->length == 2 && p->bytes[0] == 0x16);
            OA_CHECK(p->bytes[1] == static_cast<uint8_t>(call.arguments[1].offset));
            break;
        }
    }
}
} // namespace

int main() {
    KingdomsPlayer seat{};
    for (const auto& row : allocate_colour_cases) {
        seat.index = row.seat_index;
        auto owners = before(row);
        OA_CHECK(lobby::net_allocate_colour(owners, seat, row.choice) == row.result);
        OA_CHECK(owners == after(row));
    }
    for (const auto& row : release_colour_cases) {
        seat.index = row.seat_index;
        auto owners = before(row);
        lobby::net_release_player_colour(owners, seat);
        OA_CHECK(owners == after(row));
    }
    for (const auto& row : resolve_colour_cases)
        resolve(row);
    return oa::test::check_exit_status();
}
