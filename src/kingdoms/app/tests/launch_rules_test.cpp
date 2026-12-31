// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules a launch names, as the battle room takes them before it opens,
// against the game's own room for the same launches.

#include "lan.hpp"

#include "oa/data/mod_profile.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

using oa::kingdoms::app::host_settings;
using oa::kingdoms::app::LanRoom;
using oa::kingdoms::app::LanStage;
using oa::kingdoms::app::LoadProbe;
using oa::kingdoms::app::next_side;
using oa::kingdoms::netgame::launch::net_get_online_launch_block;
using oa::kingdoms::ui::frontend::FrontendMissionSetup;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/launch_rules_test.txt"
};

enum RoomRulesBuffer : int8_t {
    room_rules_room_block,
    room_rules_manager,
    room_rules_options_block,
    room_rules_table_block,
    room_rules_game,
    room_rules_info_block,
    room_rules_map_text
};

struct RoomRulesCase {
    const char* name{};
    oa::test::Ref room{};
    int32_t room_block_stage{};
    oa::test::Ref manager_options{};
    oa::test::Ref options_block_table{};
    int32_t options_block_side{};
    int32_t options_block_death{};
    int32_t options_block_units{};
    uint8_t options_block_starts{};
    uint8_t options_block_sight{};
    uint8_t options_block_mapping{};
    uint8_t options_block_cheats{};
    uint8_t options_block_no_script{};
    uint8_t options_block_watching{};
    uint8_t options_block_high{};
    uint8_t options_block_balance{};
    uint32_t table_block_slot{};
    uint32_t game_occupied{};
    oa::test::Ref game_info{};
    uint8_t game_status{};
    int32_t game_sides{};
    uint32_t game_mission{};
    uint8_t info_block_host{};
    uint16_t info_block_units{};
    uint8_t info_block_flags{};
    uint8_t info_block_flags_hi{};
    oa::test::Ref manager_ref{};
    oa::test::Ref game_ref{};
    int32_t max_units{};
    int32_t on_death{};
    int32_t line_of_sight{};
    int32_t cheats{};
    int32_t location{};
    int32_t carried{};
    int32_t watching{};
    int32_t kingdom{};
    int32_t team{};
    int32_t marked{};
    int32_t map_revealed{};
    bool max_units_written{};
    int32_t max_units_after{};
    bool on_death_written{};
    int32_t on_death_after{};
    bool line_of_sight_written{};
    int32_t line_of_sight_after{};
    bool cheats_written{};
    int32_t cheats_after{};
    bool location_written{};
    int32_t location_after{};
    bool carried_written{};
    int32_t carried_after{};
    bool watching_written{};
    int32_t watching_after{};
    bool kingdom_written{};
    int32_t kingdom_after{};
    bool team_written{};
    int32_t team_after{};
    bool marked_written{};
    int32_t marked_after{};
    bool map_revealed_written{};
    int32_t map_revealed_after{};
    /// Index into room_rules_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_rules_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomRulesCalled : uint8_t {
    room_rules_calls_load_options,
    room_rules_calls_find_control,
    room_rules_calls_refresh_players,
    room_rules_calls_set_stage,
    room_rules_calls_default_map,
    room_rules_calls_map_name,
    room_rules_calls_map_sum,
    room_rules_calls_mission_kind,
    room_rules_calls_set_team,
    room_rules_calls_set_side,
    room_rules_calls_set_caption,
    room_rules_calls_start_scores,
    room_rules_calls_watch_scores,
    room_rules_calls_finish
};

inline const auto& room_rules_cases = reference_file.cases<RoomRulesCase, 39>("room_rules");
inline const auto& room_rules_changes = reference_file.changes<78>("room_rules");
inline const auto& room_rules_calls = reference_file.calls<RoomRulesCalled, 4, 781>("room_rules");

enum LaunchedSideBuffer : int8_t { launched_side_room, launched_side_game };

struct LaunchedSideCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint32_t game_count{};
    uint8_t game_name0{};
    uint8_t game_name1{};
    uint8_t game_name2{};
    uint8_t game_name3{};
    uint8_t game_name4{};
    uint8_t game_name7{};
    oa::test::Ref owner{};
    uint8_t race_ar{};
    uint8_t race_ta{};
    uint8_t race_ve{};
    uint8_t race_zh{};
    uint8_t race_cr{};
    bool race_ar_written{};
    uint8_t race_ar_after{};
    bool race_ta_written{};
    uint8_t race_ta_after{};
    bool race_ve_written{};
    uint8_t race_ve_after{};
    bool race_zh_written{};
    uint8_t race_zh_after{};
    bool race_cr_written{};
    uint8_t race_cr_after{};
    /// Index into launched_side_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LaunchedSideCalled : uint8_t {
    launched_side_calls_side,
    launched_side_calls_online,
    launched_side_calls_set_side
};

inline const auto& launched_side_cases =
    reference_file.cases<LaunchedSideCase, 26>("launched_side");
inline const auto& launched_side_calls =
    reference_file.calls<LaunchedSideCalled, 3, 99>("launched_side");

enum JoinedRoomBuffer : int8_t { joined_room_game, joined_room_info_block };

struct JoinedRoomCase {
    const char* name{};
    uint32_t game0{};
    uint32_t game1{};
    uint32_t game2{};
    uint32_t game3{};
    uint32_t slot{};
    uint32_t creon{};
    uint8_t game_slot{};
    oa::test::Ref game_info{};
    uint8_t game_player{};
    uint8_t info_block_flags_hi{};
    oa::test::Ref owner{};
    /// Index into joined_room_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into joined_room_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum JoinedRoomCalled : uint8_t {
    joined_room_calls_join,
    joined_room_calls_add_player,
    joined_room_calls_list_players,
    joined_room_calls_send_setup,
    joined_room_calls_ask_colour
};

using JoinedRoomCall = oa::test::Call<JoinedRoomCalled, 6>;

inline const auto& joined_room_cases = reference_file.cases<JoinedRoomCase, 3>("joined_room");
inline const auto& joined_room_changes = reference_file.changes<5>("joined_room");
inline const auto& joined_room_calls = reference_file.calls<JoinedRoomCalled, 6, 15>("joined_room");

/// Returns a byte of the host's settings after a recorded call.
///
/// @param c recorded case
/// @param offset the byte's place
/// @param before the byte before the call
/// @return the byte afterwards
uint8_t info_byte(const RoomRulesCase& c, uint32_t offset, uint8_t before) {
    for (const auto& change : std::span(room_rules_changes).subspan(c.first_change, c.change_count))
        if (change.buffer == room_rules_info_block && change.offset == offset)
            return change.value;
    return before;
}

void check_recorded_rooms() {
    constexpr uint32_t units_at = 0x97, flags_at = 0x9a;
    for (const RoomRulesCase& c : room_rules_cases) {
        FrontendMissionSetup setup{};
        setup.max_units = c.max_units;
        setup.on_death = c.on_death;
        setup.line_of_sight = c.line_of_sight;
        setup.cheats = c.cheats;
        setup.location = c.location;
        setup.carried_after_location = c.carried;
        setup.watching = c.watching;
        setup.kingdom = c.kingdom;
        setup.team = c.team;
        setup.marked = c.marked;
        setup.map_revealed = c.map_revealed;
        const bool hosting = c.info_block_host != 0;
        std::ostringstream log;
        LanRoom room(hosting, log, quiet);
        const auto before = room.info(0);
        OA_CHECK(room.launch_rules(setup));
        const auto& own = room.info(0);
        if (hosting) {
            const int units = info_byte(c, units_at, 0) | info_byte(c, units_at + 1, 0) << 8;
            OA_CHECK(own.unit_modulus_low == units);
            OA_CHECK(own.flags == info_byte(c, flags_at, c.info_block_flags));
        } else {
            // A guest's own block keeps its rules; the host sends the room's.
            OA_CHECK(own.unit_modulus_low == before.unit_modulus_low);
            OA_CHECK(own.flags == before.flags);
        }
        int64_t side = -1, team = oa::kingdoms::ui::multiplayer::no_team;
        for (const auto& call : std::span(room_rules_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == room_rules_calls_set_side)
                side = call.arguments[1].offset;
            else if (call.called == room_rules_calls_set_team)
                team = call.arguments[1].offset;
        }
        OA_CHECK(own.side == side);
        OA_CHECK(room.seat_team(0) == team);
    }
}

/// A press on the side button passes over the races the launch refuses.
void check_the_races() {
    auto& live = *net_get_online_launch_block();
    for (const LaunchedSideCase& c : launched_side_cases) {
        live.race_ar = c.race_ar;
        live.race_ta = c.race_ta;
        live.race_ve = c.race_ve;
        live.race_zh = c.race_zh;
        live.race_cr = c.race_cr;
        std::vector<std::pair<uint8_t, std::string>> playable;
        for (const auto& [side, named] :
             {std::pair<uint8_t, uint8_t>{uint8_t{0}, c.game_name0},
              {uint8_t{1}, c.game_name1},
              {uint8_t{2}, c.game_name2},
              {uint8_t{3}, c.game_name3},
              {uint8_t{4}, c.game_name4},
              {uint8_t{7}, c.game_name7}})
            if (named && side < c.game_count)
                playable.emplace_back(side, std::to_string(side));
        int64_t before = -1, after = -1;
        bool launched = false;
        for (const auto& call : std::span(launched_side_calls).subspan(c.first_call, c.call_count))
            if (call.called == launched_side_calls_side)
                before = call.result.offset;
            else if (call.called == launched_side_calls_online)
                launched = call.result.offset != 0;
            else
                after = call.arguments[2].offset;
        std::size_t at = 0;
        while (at < playable.size() && playable[at].first != before)
            ++at;
        OA_CHECK(at < playable.size());
        std::ostringstream log;
        LanRoom room(true, log, quiet);
        if (launched)
            OA_CHECK(room.launch_rules(live));
        OA_CHECK(playable[next_side(playable, at, &room)].first == after);
        // A skirmish passes over none, as a room the player opened does.
        if (!launched)
            OA_CHECK(playable[next_side(playable, at, nullptr)].first == after);
    }
    live = {};
}

/// With every race refused there is no next side, and the player keeps the present one.
void check_every_race_refused() {
    auto& live = *net_get_online_launch_block();
    live.race_ar = live.race_ta = live.race_ve = live.race_zh = live.race_cr = 1;
    std::ostringstream log;
    LanRoom room(true, log, quiet);
    OA_CHECK(room.launch_rules(live));
    const std::vector<std::pair<uint8_t, std::string>> playable{{0, ""}, {3, ""}, {7, ""}};
    OA_CHECK(next_side(playable, 1, &room) == 1);
    live = {};
}

/// A guest's own settings never say that the battle allows Creon.
void check_a_guest_and_creon() {
    for (const JoinedRoomCase& c : joined_room_cases) {
        constexpr uint32_t flags_hi_at = 0x9b;
        // The others learn a guest's settings only when they are sent.
        const auto calls = std::span(joined_room_calls).subspan(c.first_call, c.call_count);
        const bool sent =
            std::ranges::count(calls, joined_room_calls_send_setup, &JoinedRoomCall::called) == 1;
        uint8_t expected = c.info_block_flags_hi;
        for (const auto& change :
             std::span(joined_room_changes).subspan(c.first_change, c.change_count))
            if (sent && change.offset == flags_hi_at)
                expected = change.value;
        FrontendMissionSetup setup{};
        std::ostringstream log;
        LanRoom room(false, log, quiet);
        LoadProbe::info(room, 0).flags_hi = c.info_block_flags_hi;
        OA_CHECK(room.launch_rules(setup));
        OA_CHECK(room.info(0).flags_hi == expected);
    }
}

/// The Darien Crusades' balance follows the kind of game the launch is.
void check_the_balance() {
    for (const uint8_t kind : {uint8_t{0}, uint8_t{1}, uint8_t{2}}) {
        FrontendMissionSetup setup{};
        setup.game_kind = kind;
        std::ostringstream log;
        LanRoom room(true, log, quiet);
        OA_CHECK(room.launch_rules(setup));
        OA_CHECK(host_settings(room.info(0)).crusades_balance == (kind != 0));
        // A launch without a password leaves the room open.
        OA_CHECK((room.info(0).flags_hi & OA_KINGDOMS_INFO_HI_PASSWORD) == 0);
    }
}

/// Only a host whose launch leaves the options open may choose the map.
void check_the_lock() {
    std::ostringstream log;
    const LanRoom host(true, log, quiet);
    const LanRoom guest(false, log, quiet);
    OA_CHECK(!host.options_locked());
    OA_CHECK(host.may_choose_map() && !guest.may_choose_map());
    net_get_online_launch_block()->lock_options = 1;
    OA_CHECK(host.options_locked() && guest.options_locked());
    OA_CHECK(!host.may_choose_map() && !guest.may_choose_map());
    *net_get_online_launch_block() = {};
}

/// A launch that leaves the options open still sets the unit limit itself.
void check_the_unit_limit() {
    std::ostringstream log;
    LanRoom opened(true, log, quiet);
    LanRoom launched(true, log, quiet);
    FrontendMissionSetup setup{};
    setup.max_units = 250;
    OA_CHECK(launched.launch_rules(setup));
    OA_CHECK(opened.may_choose_rules() && opened.may_choose_units());
    OA_CHECK(launched.may_choose_rules() && !launched.may_choose_units());
    LoadProbe::reach(launched, LanStage::seated);
    OA_CHECK(!launched.choose_units(100).empty());
    OA_CHECK(launched.settings().unit_modulus == 250);
    LoadProbe::reach(launched, LanStage::idle);
}

/// A mod's profile sets the limit a host's room starts with and the least and most it can
/// have, a launched battle's too. One that keeps the original three numbers sets none.
void check_a_profiles_unit_limits() {
    oa::data::mod_profile::ModProfile profile{};
    auto& limits = profile.kingdoms.emplace().limits;
    std::ostringstream log;
    const auto chosen = [&](LanRoom& room, int32_t units) {
        LoadProbe::reach(room, LanStage::seated);
        OA_CHECK(room.choose_units(units).empty());
        LoadProbe::reach(room, LanStage::idle);
        return room.settings().unit_modulus;
    };
    const auto launched = [&](int32_t units) {
        LanRoom room(true, log, quiet);
        room.limit_units(&profile);
        FrontendMissionSetup setup{};
        setup.max_units = units;
        OA_CHECK(room.launch_rules(setup));
        return room.settings().unit_modulus;
    };
    {
        LanRoom room(true, log, quiet);
        room.limit_units(&profile);
        OA_CHECK(room.settings().unit_modulus == 150);
        OA_CHECK(room.unit_floor() == 20 && room.unit_ceiling() == 1500);
        OA_CHECK(launched(0) == 150 && launched(900) == 500 && launched(1) == 20);
    }
    limits.default_limit = 60;
    limits.minimum = 40;
    limits.maximum = 90;
    LanRoom room(true, log, quiet);
    room.limit_units(&profile);
    OA_CHECK(room.settings().unit_modulus == 60);
    OA_CHECK(room.unit_floor() == 40 && room.unit_ceiling() == 90);
    OA_CHECK(chosen(room, 1500) == 90 && chosen(room, 20) == 40 && chosen(room, 75) == 75);
    OA_CHECK(launched(0) == 60 && launched(400) == 90 && launched(20) == 40);
    // A guest's own number stays; the host sends the room's.
    LanRoom guest(false, log, quiet);
    const auto before = guest.info(0).unit_modulus_low;
    guest.limit_units(&profile);
    OA_CHECK(guest.info(0).unit_modulus_low == before);
}

} // namespace

int main() {
    check_recorded_rooms();
    check_the_races();
    check_every_race_refused();
    check_a_guest_and_creon();
    check_the_balance();
    check_the_lock();
    check_the_unit_limit();
    check_a_profiles_unit_limits();
    return oa::test::check_exit_status();
}
