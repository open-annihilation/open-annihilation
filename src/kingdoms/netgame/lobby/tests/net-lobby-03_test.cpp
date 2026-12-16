// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/lobby/selection.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/test/check.hpp"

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

// Reference cases, generated: set zpsrmrsnvx, 4 cases. Do not edit by hand.
enum SearchBuffer : int8_t { search_dialog, search_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SearchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SearchCase {
    uint8_t text_input[20]{};
    /// Index into search_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SearchCase search_cases[] = {
    {{0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 7},
    {{104u, 111u, 115u, 116u, 0u, 117u, 110u, 114u, 101u, 97u,
      100u, 0u,   0u,   0u,   0u, 0u,   0u,   0u,   0u,   0u},
     7,
     7},
    {{50u, 53u, 53u, 46u, 50u, 53u, 53u, 46u, 50u, 53u,
      53u, 46u, 50u, 53u, 53u, 0u,  0u,  0u,  0u,  0u},
     14,
     7},
    {{97u,  98u,  99u,  100u, 101u, 102u, 103u, 104u, 105u, 106u,
      107u, 108u, 109u, 110u, 111u, 112u, 113u, 114u, 115u, 0u},
     21,
     7},
};

enum SearchCalled : uint8_t {
    search_calls_lock,
    search_calls_acquire,
    search_calls_find,
    search_calls_copy_text,
    search_calls_refresh,
    search_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SearchCall {
    SearchCalled called{};
    uint8_t argument_count{};
    SearchRef arguments[3]{};
    SearchRef result{};
};

inline constexpr SearchCall search_calls[] = {
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {search_calls_find, 2, {{-3, 0}, {-3, 0}}, {search_dialog, 0}},
    {search_calls_copy_text, 3, {{search_dialog, 313}, {-3, 0}, {-1, 16}}, {search_dialog, 313}},
    {search_calls_refresh, 1, {{search_dialog, 0}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {search_calls_find, 2, {{-3, 0}, {-3, 0}}, {search_dialog, 0}},
    {search_calls_copy_text, 3, {{search_dialog, 313}, {-3, 0}, {-1, 16}}, {search_dialog, 313}},
    {search_calls_refresh, 1, {{search_dialog, 0}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {search_calls_find, 2, {{-3, 0}, {-3, 0}}, {search_dialog, 0}},
    {search_calls_copy_text, 3, {{search_dialog, 313}, {-3, 0}, {-1, 16}}, {search_dialog, 313}},
    {search_calls_refresh, 1, {{search_dialog, 0}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {search_calls_find, 2, {{-3, 0}, {-3, 0}}, {search_dialog, 0}},
    {search_calls_copy_text, 3, {{search_dialog, 313}, {-3, 0}, {-1, 16}}, {search_dialog, 313}},
    {search_calls_refresh, 1, {{search_dialog, 0}}, {-1, 0}},
    {search_calls_lock, 0, {}, {-1, 8123}},
    {search_calls_release, 1, {{-1, 8123}}, {-1, 0}},
};

// End of reference cases zpsrmrsnvx.
// Reference cases, generated: set xzggpjjqnx, 5 cases. Do not edit by hand.
enum SeatBuffer : int8_t { seat_game, seat_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatRef {
    int8_t buffer{};
    int64_t offset{};
};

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
    SeatRef root{};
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

inline constexpr SeatCase seat_cases[] = {
    {1,
     16909060u,
     2557891634u,
     2309737967u,
     3u,
     1u,
     12345678u,
     8u,
     3u,
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {seat_game, 0},
     0,
     true,
     -1,
     0,
     21,
     0,
     9},
    {1,
     16909060u,
     2557891634u,
     2309737967u,
     3u,
     1u,
     12345678u,
     8u,
     3u,
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {seat_game, 0},
     9,
     true,
     -1,
     21,
     15,
     9,
     9},
    {0,
     16909060u,
     2557891634u,
     2309737967u,
     3u,
     1u,
     12345678u,
     8u,
     3u,
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {seat_game, 0},
     9,
     true,
     -1,
     36,
     0,
     18,
     4},
    {257,
     16909060u,
     2557891634u,
     2309737967u,
     3u,
     1u,
     12345678u,
     8u,
     3u,
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {seat_game, 0},
     0,
     true,
     -1,
     36,
     0,
     22,
     4},
    {-1,
     16909060u,
     2557891634u,
     2309737967u,
     3u,
     1u,
     12345678u,
     8u,
     3u,
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {79u, 108u, 100u, 110u, 97u, 109u, 101u, 0u},
     {seat_game, 0},
     -1,
     false,
     0,
     36,
     0,
     26,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeatChange seat_changes[] = {
    {seat_game, 9220, 0x00},  {seat_game, 9221, 0x00},  {seat_game, 9222, 0x00},
    {seat_game, 9223, 0x00},  {seat_game, 9224, 0xff},  {seat_game, 9225, 0xff},
    {seat_game, 9226, 0xff},  {seat_game, 9227, 0xff},  {seat_game, 9232, 0x00},
    {seat_game, 9233, 0x00},  {seat_game, 9234, 0x00},  {seat_game, 9235, 0x00},
    {seat_game, 9297, 0x01},  {seat_game, 9304, 0x45},  {seat_game, 9305, 0x6d},
    {seat_game, 9306, 0x70},  {seat_game, 9307, 0x74},  {seat_game, 9308, 0x79},
    {seat_game, 9309, 0x00},  {seat_game, 9454, 0x00},  {seat_setup, 132, 0x00},
    {seat_game, 11668, 0x00}, {seat_game, 11672, 0xff}, {seat_game, 11673, 0xff},
    {seat_game, 11674, 0xff}, {seat_game, 11675, 0xff}, {seat_game, 11680, 0x00},
    {seat_game, 11745, 0x01}, {seat_game, 11752, 0x45}, {seat_game, 11753, 0x6d},
    {seat_game, 11754, 0x70}, {seat_game, 11755, 0x74}, {seat_game, 11756, 0x79},
    {seat_game, 11757, 0x00}, {seat_game, 11902, 0x00}, {seat_setup, 132, 0x00},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatCall {
    SeatCalled called{};
    uint8_t argument_count{};
    SeatRef arguments[2]{};
    SeatRef result{};
};

inline constexpr SeatCall seat_calls[] = {
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {seat_calls_reject, 2, {{-1, 2557891634}, {-1, 1}}, {-1, 1}},
    {seat_calls_status, 2, {{seat_game, 9220}, {-1, 0}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_send_setup, 0, {}, {-1, 0}},
    {seat_calls_update, 2, {{-1, 4}, {-1, 3}}, {-1, 4}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {seat_calls_reject, 2, {{-1, 12345678}, {-1, 1}}, {-1, 1}},
    {seat_calls_status, 2, {{seat_game, 11668}, {-1, 0}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_send_setup, 0, {}, {-1, 0}},
    {seat_calls_update, 2, {{-1, 4}, {-1, 3}}, {-1, 4}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_release, 1, {{-1, 8123}}, {-1, 0}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_acquire, 1, {{-1, 8123}}, {-1, 369}},
    {seat_calls_lock, 0, {}, {-1, 8123}},
    {seat_calls_release, 1, {{-1, 8123}}, {-1, 0}},
};
// End of reference cases xzggpjjqnx.

/// Checks the search address between finding the dialog and refreshing the game list.
void check_search() {
    for (const auto& row : search_cases) {
        const auto calls = std::span(search_calls).subspan(row.first_call, row.call_count);
        const auto& copy = calls[3];
        OA_CHECK(copy.called == search_calls_copy_text);
        OA_CHECK(copy.arguments[0].buffer == search_dialog);
        OA_CHECK(copy.arguments[0].offset == offsetof(ui::frontend::SelectGame, search_address));
        OA_CHECK(copy.arguments[2].offset == sizeof(ui::frontend::SelectGame::search_address));

        ui::frontend::SelectGame dialog{};
        auto bytes = std::as_writable_bytes(std::span(&dialog, 1));
        std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
        auto expected = dialog;
        const auto* text = reinterpret_cast<const char*>(row.text_input);
        const auto limit = static_cast<size_t>(copy.arguments[2].offset);
        const auto length = std::min(std::strlen(text), limit - 1);
        std::memcpy(expected.search_address, text, length);
        expected.search_address[length] = '\0';
        lobby::net_copy_search_address(dialog, text);
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof dialog) == 0);
    }
}

// Reference cases, generated: set wnkktmjwyn, 2 cases. Do not edit by hand.
enum RejectionUpdatesBuffer : int8_t { rejection_updates_game, rejection_updates_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RejectionUpdatesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RejectionUpdatesCase {
    const char* name{};
    uint32_t game_phase{};
    uint8_t game_local{};
    uint8_t game_enable{};
    RejectionUpdatesRef game_info0{};
    RejectionUpdatesRef game_info1{};
    RejectionUpdatesRef game_info2{};
    RejectionUpdatesRef game_info3{};
    RejectionUpdatesRef game_info4{};
    RejectionUpdatesRef game_info5{};
    RejectionUpdatesRef game_info6{};
    RejectionUpdatesRef game_info7{};
    RejectionUpdatesRef game_info8{};
    RejectionUpdatesRef game_info9{};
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
    RejectionUpdatesRef match{};
    /// Index into rejection_updates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RejectionUpdatesCase rejection_updates_cases[] = {
    {"removed_0",
     0u,
     0u,
     1u,
     {rejection_updates_setup, 0},
     {rejection_updates_setup, 156},
     {rejection_updates_setup, 312},
     {rejection_updates_setup, 468},
     {rejection_updates_setup, 624},
     {rejection_updates_setup, 780},
     {rejection_updates_setup, 936},
     {rejection_updates_setup, 1092},
     {rejection_updates_setup, 1248},
     {rejection_updates_setup, 1404},
     0u,
     4294967295u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     3u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     12345678u,
     3u,
     8u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {rejection_updates_game, 0},
     0,
     1},
    {"removed_9",
     0u,
     0u,
     1u,
     {rejection_updates_setup, 0},
     {rejection_updates_setup, 156},
     {rejection_updates_setup, 312},
     {rejection_updates_setup, 468},
     {rejection_updates_setup, 624},
     {rejection_updates_setup, 780},
     {rejection_updates_setup, 936},
     {rejection_updates_setup, 1092},
     {rejection_updates_setup, 1248},
     {rejection_updates_setup, 1404},
     16909060u,
     2557891634u,
     3u,
     2309737967u,
     0u,
     1u,
     305419889u,
     3u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     4294967295u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {rejection_updates_game, 0},
     1,
     1},
};

enum RejectionUpdatesCalled : uint8_t { rejection_updates_calls_direct };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RejectionUpdatesCall {
    RejectionUpdatesCalled called{};
    uint8_t argument_count{};
    RejectionUpdatesRef arguments[4]{};
    RejectionUpdatesRef result{};
};

inline constexpr RejectionUpdatesCall rejection_updates_calls[] = {
    {rejection_updates_calls_direct,
     4,
     {{-1, 4294967295}, {-1, 305419889}, {-2, 0}, {-1, 10}},
     {-1, 1}},
    {rejection_updates_calls_direct,
     4,
     {{-1, 4294967295}, {-1, 305419889}, {-2, 0}, {-1, 10}},
     {-1, 1}},
};
// End of reference cases wnkktmjwyn.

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
    check_search();
    check_decisions(true);
    check_decisions(false);
    return oa::test::check_exit_status();
}
