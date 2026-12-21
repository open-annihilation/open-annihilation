// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A War Room launch reply stored for the Kingdoms application, a refused
// reply, the route of a launch with an overlay, and a battle request through
// the bound requester.

#include "oa/boneyards/kingdoms_launch.hpp"

#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/netgame/socket/overlay_route.hpp"
#include "oa/test/check.hpp"

#include <string>

namespace {

using oa::boneyards::LaunchReport;
using namespace oa::boneyards::kingdoms_launch;

bool g_requested{};
bool g_hosting{};
std::string g_game_id{};
std::string g_password{};

bool record_request(bool hosting, const char* game_id, const char* password) {
    g_requested = true;
    g_hosting = hosting;
    g_game_id = game_id != nullptr ? game_id : "";
    g_password = password != nullptr ? password : "";
    return true;
}

LaunchReport reply(bool creator, int32_t result) {
    LaunchReport launch{};
    launch.game_id = "c0ffee0a11b223";
    launch.session = "c0ffee0a11b223";
    launch.address = "10.66.1.10";
    launch.password = "secret";
    launch.creator = creator;
    launch.mission = "abnar's terrace";
    launch.result = result;
    return launch;
}

/// An overlay launch on this machine, for the overlay address 10.66.1.`last`.
oa::boneyards::OverlayLaunch overlay(uint8_t last) {
    oa::boneyards::OverlayLaunch fields{};
    fields.overlay_ip[0] = 10;
    fields.overlay_ip[1] = 66;
    fields.overlay_ip[2] = 1;
    fields.overlay_ip[3] = last;
    fields.key[0] = 1;
    fields.key_len = 32;
    fields.key_id = last;
    fields.relay_host = "127.0.0.1";
    fields.relay_port = 9;
    fields.creator = true;
    return fields;
}

/// The last byte of the address the installed route gives this machine, or
/// 0 with no route.
int routed_address() {
    const auto* route = oa::netgame::sock::overlay_route();
    uint8_t ip[4]{};
    return route != nullptr && route->self_address(route->context, ip) ? ip[3] : 0;
}

/// A launch's route comes with the launch when it is taken, so a reply that
/// arrives while a battle plays leaves that battle's route alone.
void a_route_belongs_to_its_battle() {
    const auto first = overlay(10);
    OA_CHECK(note_launch(reply(true, 0), &first, {"oa_host"}));
    OA_CHECK(routed_address() == 0);
    const auto plan = take_launch();
    OA_CHECK(plan && plan->has_overlay);
    OA_CHECK(routed_address() == 10);

    const auto second = overlay(12);
    OA_CHECK(note_launch(reply(true, 0), &second, {"oa_host"}));
    OA_CHECK(routed_address() == 10);
    finish_launch();
    OA_CHECK(routed_address() == 0);
    OA_CHECK(take_launch().has_value());
    OA_CHECK(routed_address() == 12);
    finish_launch();
    OA_CHECK(routed_address() == 0);
}

/// A launch's rules are the network game's live settings while its battle
/// plays: not before it is taken, and not after its end.
void the_rules_live_with_their_battle() {
    const auto& live = *oa::kingdoms::netgame::launch::net_get_online_launch_block();
    oa::boneyards::TerritoryAnswer fields{};
    fields.fields = {
        {"max_units", "250", oa::boneyards::AnswerFieldKind::unsigned_number},
        {"tournament", "1", oa::boneyards::AnswerFieldKind::signed_number}
    };
    LaunchReport first = reply(true, 0);
    first.fields = &fields;
    OA_CHECK(note_launch(first, nullptr, {"oa_host", true, false}));
    OA_CHECK(live.from_service == 0);
    const auto plan = take_launch();
    OA_CHECK(plan && plan->setup.max_units == 250 && plan->setup.game_kind == 1);
    OA_CHECK(live.from_service == 1 && live.max_units == 250 && live.tournament == 1);

    OA_CHECK(note_launch(reply(true, 0), nullptr, {"oa_host"}));
    OA_CHECK(live.max_units == 250 && live.tournament == 1);
    finish_launch();
    OA_CHECK(live.from_service == 0 && live.max_units == 0 && live.tournament == 0);
    OA_CHECK(take_launch().has_value());
    OA_CHECK(live.max_units == 200 && live.tournament == 0 && live.game_kind == 0);
    finish_launch();
}

/// A battle with the fifth race launches only where The Iron Plague is
/// installed; elsewhere the player is told, and nothing is stored.
void the_fifth_race_needs_its_expansion() {
    oa::boneyards::TerritoryAnswer fields{};
    fields.fields = {{"5th_race", "1", oa::boneyards::AnswerFieldKind::signed_number}};
    LaunchReport launch = reply(true, 0);
    launch.fields = &fields;
    std::string notice;
    OA_CHECK(!note_launch(launch, nullptr, {"oa_host", true, false}, &notice));
    OA_CHECK(notice == "NEED_EXPANSION_TO_PLAY" && !launch_pending());
    OA_CHECK(!note_launch(launch, nullptr, {"oa_host", true, false}));
    notice.clear();
    OA_CHECK(note_launch(launch, nullptr, {"oa_host", true, true}, &notice));
    OA_CHECK(notice.empty() && launch_pending());
    drop_launch();
    // The dialogues tell a refusal of the service's own.
    launch.result = 5;
    OA_CHECK(!note_launch(launch, nullptr, {"oa_host", true, true}, &notice) && notice.empty());
}

} // namespace

int main() {
    a_route_belongs_to_its_battle();
    the_rules_live_with_their_battle();
    the_fifth_race_needs_its_expansion();

    // A refused reply launches nothing.
    OA_CHECK(!note_launch(reply(true, 1), nullptr, {"oa_host"}));
    OA_CHECK(!launch_pending());
    OA_CHECK(!take_launch().has_value());

    // A plain reply is stored whole for the application to take once.
    OA_CHECK(note_launch(reply(true, 0), nullptr, {"oa_host"}));
    OA_CHECK(launch_pending());
    const auto plan = take_launch();
    OA_CHECK(plan.has_value());
    if (plan) {
        OA_CHECK(plan->hosting);
        OA_CHECK(plan->game_id == "c0ffee0a11b223");
        OA_CHECK(plan->session == "c0ffee0a11b223");
        OA_CHECK(plan->address == "10.66.1.10");
        OA_CHECK(plan->password == "secret");
        OA_CHECK(plan->mission == "abnar's terrace");
        OA_CHECK(plan->player == "oa_host");
        OA_CHECK(!plan->has_overlay);
    }
    OA_CHECK(!launch_pending());
    OA_CHECK(!take_launch().has_value());

    // A join reply hosts nothing, and dropping leaves nothing stored.
    OA_CHECK(note_launch(reply(false, 0), nullptr, {"oa_joiner"}));
    drop_launch();
    OA_CHECK(!launch_pending());

    // A launch stored while a battle ends is kept for the next battle;
    // leaving the War Room drops it.
    OA_CHECK(note_launch(reply(true, 0), nullptr, {"oa_host"}));
    finish_launch();
    OA_CHECK(launch_pending());
    drop_launch();
    OA_CHECK(!launch_pending());

    // No relay failure has been reported yet.
    OA_CHECK(!take_relay_failure());

    // With no requester bound, a battle request fails. Bound, it reaches
    // the War Room session with the battle it names.
    OA_CHECK(!request_battle(false, "c0ffee0a11b223", "secret"));
    bind_battle_requester(record_request);
    OA_CHECK(request_battle(false, "c0ffee0a11b223", "secret"));
    OA_CHECK(g_requested && !g_hosting);
    OA_CHECK(g_game_id == "c0ffee0a11b223" && g_password == "secret");
    OA_CHECK(request_battle(true, "c0ffee0a11b223", ""));
    OA_CHECK(g_hosting && g_game_id.empty() && g_password.empty());
    bind_battle_requester(nullptr);
    OA_CHECK(!request_battle(true, "", ""));
    return oa::test::check_exit_status();
}
