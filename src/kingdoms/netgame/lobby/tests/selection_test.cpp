// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/lobby/selection.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/lobby/tests/cases/selection_test.txt"
};

enum SeatBuffer : int8_t { seat_game, seat_setup };

struct SeatCase {
    int32_t answer{};
    uint32_t game_first_used{};
    uint32_t game_first_id{};
    uint32_t game_first_group{};
    uint8_t game_first_status{};
    uint32_t game_last_used{};
    uint32_t game_last_id{};
    uint32_t game_last_group{};
    uint8_t game_last_status{};
    uint8_t game_first_name[8]{};
    uint8_t game_last_name[8]{};
    oa::test::Ref root{};
    int32_t selected{};
    bool selected_written{};
    int32_t selected_after{};
    /// Index into seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatCalled : uint8_t {
    seat_calls_lock,
    seat_calls_acquire,
    seat_calls_release,
    seat_calls_reject,
    seat_calls_status,
    seat_calls_refresh,
    seat_calls_send_setup,
    seat_calls_update
};

using SeatCall = oa::test::Call<SeatCalled, 2>;

inline const auto& seat_cases = reference_file.cases<SeatCase, 5>("seat");
inline const auto& seat_changes = reference_file.changes<36>("seat");
inline const auto& seat_calls = reference_file.calls<SeatCalled, 2, 30>("seat");

enum RejectionUpdatesBuffer : int8_t { rejection_updates_game, rejection_updates_setup };

struct RejectionUpdatesCase {
    const char* name{};
    uint32_t game_phase{};
    uint8_t game_local{};
    uint8_t game_enable{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_group0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_group1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_id2{};
    uint8_t game_status2{};
    uint32_t game_group2{};
    uint8_t game_index2{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_group9{};
    uint8_t game_index9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    uint32_t game_group10{};
    uint8_t game_index10{};
    uint32_t game_sum0_0{};
    uint32_t game_sum0_1{};
    uint32_t game_sum0_9{};
    uint32_t game_sum1_0{};
    uint32_t game_sum1_1{};
    uint32_t game_sum1_9{};
    uint32_t game_sum2_0{};
    uint32_t game_sum2_1{};
    uint32_t game_sum2_9{};
    uint32_t game_sum9_0{};
    uint32_t game_sum9_1{};
    uint32_t game_sum9_9{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    uint8_t setup_colour0{};
    uint8_t setup_colour1{};
    uint8_t setup_colour9{};
    uint8_t setup_first{};
    uint8_t setup_last{};
    oa::test::Ref match{};
    /// Index into rejection_updates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RejectionUpdatesCalled : uint8_t { rejection_updates_calls_direct };

inline const auto& rejection_updates_cases =
    reference_file.cases<RejectionUpdatesCase, 2>("rejection_updates");
inline const auto& rejection_updates_calls =
    reference_file.calls<RejectionUpdatesCalled, 4, 2>("rejection_updates");

struct Room {
    KingdomsGame game{};
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    KingdomsPlayerInfo info[11]{};
    std::array<uint8_t, 6> packet{};
    records::Session session{game, network, world, info, packet};
    ui::frontend::screens::ScreenHooks screen{};
    int32_t selected{};
    int32_t initial{};
    uint32_t dropped{};
    const RejectionUpdatesCase& updates;
    int depth{};
    /// Notifications observed by the dialog, including directed player setup.
    std::vector<SeatCall> calls_seen;

    /// Installs the screen lock and the session services the rejection uses.
    Room(const SeatCase& row, bool grouped)
        : selected(row.selected), initial(row.selected),
          updates(rejection_updates_cases[row.selected == 9 ? 1 : 0]) {
        auto& first = game.players[0];
        first.occupied = row.game_first_used;
        first.directplay_id = row.game_first_id;
        first.group = row.game_first_group;
        first.status = row.game_first_status;
        std::memcpy(first.name, row.game_first_name, sizeof row.game_first_name);
        auto& last = game.players[9];
        last.occupied = row.game_last_used;
        last.directplay_id = row.game_last_id;
        last.group = row.game_last_group;
        last.status = row.game_last_status;
        std::memcpy(last.name, row.game_last_name, sizeof row.game_last_name);
        std::memset(info, 0xa5, sizeof info);

        if (grouped) {
            // An ungrouped mirrored host makes the setup send observable.
            game.send_enable = updates.game_enable;
            auto& host = game.players[1];
            host.index = updates.game_index1;
            host.occupied = updates.game_used1;
            host.status = updates.game_status1;
            host.directplay_id = updates.game_id1;
            info[0].host = updates.setup_host0;
            info[1].host = updates.setup_host1;
            info[9].host = updates.setup_host9;
        } else {
            // One local sender leaves exactly one peer after either rejection.
            game.send_enable = OA_KINGDOMS_SEND_ENABLE;
            game.local_seat = 1;
            auto& local = game.players[1];
            local.occupied = 1;
            local.status = 1;
            local.index = 1;
            local.directplay_id = 305419889;
            local.group = 1;
        }

        screen.context = this;
        screen.text_lock = [](void* context) -> oa_ref32 {
            auto& room = *static_cast<Room*>(context);
            OA_CHECK(room.selected == (room.depth ? -1 : room.initial));
            room.calls_seen.push_back({seat_calls_lock, 0, {}, {-1, 8123}});
            return 8123;
        };
        screen.text_acquire = [](void* context, oa_ref32 lock) {
            auto& room = *static_cast<Room*>(context);
            ++room.depth;
            room.calls_seen.push_back({seat_calls_acquire, 1, {{-1, lock}}});
        };
        screen.text_release = [](void* context, oa_ref32 lock) {
            auto& room = *static_cast<Room*>(context);
            --room.depth;
            room.calls_seen.push_back({seat_calls_release, 1, {{-1, lock}}});
        };

        auto& hooks = session.hooks;
        hooks.context = this;
        if (grouped)
            hooks.direct = [](void* context,
                              uint32_t from,
                              uint32_t to,
                              std::span<const uint8_t> bytes,
                              records::Delivery delivery) -> uint32_t {
                auto& room = *static_cast<Room*>(context);
                const auto& setup = room.updates;
                OA_CHECK(room.depth == 1 && room.selected == room.initial);
                OA_CHECK(room.game.players[0].occupied == setup.game_used0);
                OA_CHECK(room.game.players[9].occupied == setup.game_used9);
                OA_CHECK(setup.call_count == 1);
                const auto& request = rejection_updates_calls[setup.first_call];
                OA_CHECK(from == request.arguments[0].offset && to == request.arguments[1].offset);
                OA_CHECK(bytes.size() == static_cast<size_t>(request.arguments[3].offset));
                OA_CHECK(delivery == records::Delivery::normal);
                constexpr std::array<uint8_t, 10> message{
                    0x1f, 0, 0x71, 0x56, 0x34, 0x12, 0xff, 0xff, 0xff, 0xff
                };
                OA_CHECK(std::ranges::equal(bytes, message));
                room.calls_seen.push_back({seat_calls_send_setup});
                return static_cast<uint32_t>(request.result.offset);
            };
        hooks.broadcast = [](void* context,
                             uint32_t,
                             std::span<const uint8_t> bytes,
                             records::Delivery) -> uint32_t {
            auto& room = *static_cast<Room*>(context);
            OA_CHECK(room.depth == 1);
            OA_CHECK(std::strcmp(room.game.players[room.initial].name, "Oldname") == 0);
            OA_CHECK(bytes.size() == 6);
            OA_CHECK(bytes.front() == 25);
            const auto id = oa::base::bytes::load_le32(bytes.data() + 1);
            room.calls_seen.push_back({seat_calls_reject, 2, {{-1, id}, {-1, bytes[5]}}});
            return 1;
        };
        if (!grouped)
            hooks.direct = [](void* context,
                              uint32_t from,
                              uint32_t to,
                              std::span<const uint8_t> bytes,
                              records::Delivery mode) -> uint32_t {
                auto& room = *static_cast<Room*>(context);
                OA_CHECK(room.depth == 1 && room.selected == room.initial);
                OA_CHECK(from == 305419889);
                OA_CHECK(to == (room.initial == 0 ? 12345678u : 2557891634u));
                OA_CHECK(mode == records::Delivery::normal);
                OA_CHECK(bytes.size() == 157 && bytes.front() == 30);
                OA_CHECK(std::ranges::all_of(bytes.subspan(1), [](uint8_t b) {
                    return b == 0xa5;
                }));
                room.calls_seen.push_back({seat_calls_send_setup});
                return 1;
            };
        hooks.drop = [](void* context, uint32_t id) { static_cast<Room*>(context)->dropped = id; };
        hooks.set_status = [](void* context, KingdomsPlayer& player, uint8_t status) {
            auto& room = *static_cast<Room*>(context);
            const auto slot = &player - room.game.players;
            const auto position = offsetof(KingdomsGame, players) + sizeof(KingdomsPlayer) * slot;
            room.calls_seen.push_back(
                {seat_calls_status, 2, {{seat_game, static_cast<int64_t>(position)}, {-1, status}}}
            );
            OA_CHECK(std::strcmp(player.name, "Empty") == 0);
            OA_CHECK(player.occupied != 0);
            OA_CHECK(player.directplay_id == room.dropped);
            OA_CHECK(player.group != 0);
            player.status = status;
            auto setup = std::bit_cast<KingdomsNetPlayerSetup>(room.info[slot]);
            if (status != 3)
                setup.role = status;
            room.info[slot] = std::bit_cast<KingdomsPlayerInfo>(setup);
        };
        hooks.refresh = [](void* context) {
            auto& room = *static_cast<Room*>(context);
            const auto& player = room.game.players[room.initial];
            OA_CHECK(player.occupied == 0 && player.directplay_id == 0xffffffffu);
            OA_CHECK(player.group == 0 && player.status == 0);
            room.calls_seen.push_back({seat_calls_refresh});
        };
        hooks.update = [](void* context, int32_t event, uint8_t audience) {
            auto& room = *static_cast<Room*>(context);
            OA_CHECK(room.depth == 1 && room.selected == room.initial);
            room.calls_seen.push_back({seat_calls_update, 2, {{-1, event}, {-1, audience}}});
        };
    }
};

/// Checks every changed byte and compares the calls in order, including their objects.
void check_decisions(bool grouped) {
    for (const auto& row : seat_cases) {
        Room room(row, grouped);
        auto expected = room.game;
        auto expected_info = std::to_array(room.info);
        for (const auto& change :
             std::span(seat_changes).subspan(row.first_change, row.change_count)) {
            auto bytes = change.buffer == seat_game
                             ? std::as_writable_bytes(std::span(&expected, 1))
                             : std::as_writable_bytes(std::span(&expected_info[row.selected], 1));
            bytes[change.offset] = std::byte{change.value};
        }
        // The remaining peer remembers the local setup after a confirmed rejection.
        if (!grouped && row.answer == 1)
            expected.players[row.selected == 0 ? 9 : 0].setup_checksums[1] = 3838443660u;
        lobby::net_reject_selected_seat(room.session, room.selected, row.answer, room.screen);
        OA_CHECK(room.selected == (row.selected_written ? row.selected_after : row.selected));
        OA_CHECK(room.depth == 0);
        OA_CHECK(std::memcmp(&room.game, &expected, sizeof expected) == 0);
        OA_CHECK(std::memcmp(room.info, expected_info.data(), sizeof room.info) == 0);
        const auto& calls_seen = room.calls_seen;
        OA_CHECK(calls_seen.size() == row.call_count);
        for (size_t i = 0; i < row.call_count && i < calls_seen.size(); ++i) {
            const auto& wanted = seat_calls[row.first_call + i];
            const auto& got = calls_seen[i];
            OA_CHECK(got.called == wanted.called);
            OA_CHECK(got.argument_count == wanted.argument_count);
            for (size_t j = 0; j < wanted.argument_count; ++j) {
                OA_CHECK(got.arguments[j].buffer == wanted.arguments[j].buffer);
                OA_CHECK(got.arguments[j].offset == wanted.arguments[j].offset);
            }
        }
    }
}

} // namespace

int main() {
    check_decisions(true);
    check_decisions(false);
    return oa::test::check_exit_status();
}
