// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Follow offers through the lobby and screen choices to the requests the service receives.
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/boneyards/screens/matchmaking.hpp"
#include "oa/boneyards/screens/quickplay.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <string>

namespace {

using namespace oa::boneyards;

const std::string longest_game = "0c0ffee0-d15e-a501-1234-56789abcdef0";
const std::string longest_offer = "a1b2c3d4-e5f6-0789-0123-456789abcdef";

/// Checks the complete next wire record, including the last character of its id.
void expect_record(std::size_t index, const std::string& expected) {
    ReplaySent sent{};
    OA_CHECK(rover_replay_sent(index, &sent));
    OA_CHECK(sent.request == ReplayRequest::record);
    if (sent.text != expected)
        std::fprintf(stderr, "Expected %s, received %s\n", expected.c_str(), sent.text);
    OA_CHECK(sent.text == expected);
}

/// Tries each possible outcome of the same offer while the search is open.
void check_offer(BoneyardsService& service, const std::string& game, const std::string& offer) {
    QuickPlayQuery query{};
    OA_CHECK(service.quickplay_join(service.user, &query) == ServiceResult::pending);
    service.pump(service.user);
    QuickPlayNotice found{};
    QuickPlayNotice withdrawn{};
    OA_CHECK(service.quickplay_take(service.user, &found));
    OA_CHECK(found.kind == QuickPlayNoticeKind::found);
    OA_CHECK(service.quickplay_take(service.user, &withdrawn));
    OA_CHECK(withdrawn.kind == QuickPlayNoticeKind::withdrawn);
    OA_CHECK(withdrawn.withdrawn.game_known && withdrawn.withdrawn.game_id == game);
    OA_CHECK(withdrawn.withdrawn.offer_id == offer);

    screens::QuickPlay play{};
    screens::quickplay_init(&play);
    screens::quickplay_find(&play);
    OA_CHECK(screens::quickplay_apply_found(&play, &found.found).show_offer);
    auto expired = play;
    OA_CHECK(screens::quickplay_apply_withdrawn(&expired, &withdrawn.withdrawn).close_offer);
    OA_CHECK(expired.searching && !expired.offer_open);

    auto declined = play;
    const auto no = screens::quickplay_decide(&declined, 0);
    OA_CHECK(no.close_offer && !no.launch_join && declined.searching);
    OA_CHECK(declined.declined_game_id == game);
    OA_CHECK(!screens::quickplay_apply_found(&declined, &found.found).show_offer);
    const auto first = rover_replay_sent_count();
    OA_CHECK(
        service.quickplay_answer(service.user, declined.offer_id, 0) == ServiceResult::pending
    );
    service.pump(service.user);
    expect_record(
        first, "{[GameManager<I:accept=0><S:command=quickplay_answer><S:offer_id=" + offer + ">]}"
    );

    const auto yes = screens::quickplay_decide(&play, 1);
    OA_CHECK(yes.launch_join && !yes.launch_host && play.launch_pending);
    OA_CHECK(service.quickplay_answer(service.user, play.offer_id, 1) == ServiceResult::pending);
    if (yes.launch_join)
        OA_CHECK(
            service.join_game(service.user, play.offer_area, play.offer_game_id, nullptr) ==
            ServiceResult::pending
        );
    service.pump(service.user);
    expect_record(
        first + 1,
        "{[GameManager<I:accept=1><S:command=quickplay_answer><S:offer_id=" + offer + ">]}"
    );
    expect_record(
        first + 2, "{[GameManager<U:area_id=709><S:command=join_game><S:game_id=" + game + ">]}"
    );
}

/// Checks both the opponent's offer and the battle assigned after answering.
void check_matchmaking(BoneyardsService& service) {
    MatchmakingQuery query{};
    OA_CHECK(service.matchmaking_join(service.user, &query) == ServiceResult::pending);
    service.pump(service.user);
    MatchmakingNotice notice{};
    OA_CHECK(service.matchmaking_take(service.user, &notice));
    OA_CHECK(notice.kind == MatchmakingNoticeKind::found);
    screens::MatchmakingChoices choices{};
    OA_CHECK(screens::matchmaking_apply_found(&choices, &notice.found).show_offer);
    const auto at = rover_replay_sent_count();
    OA_CHECK(
        service.matchmaking_answer(service.user, choices.offer_id, 1) == ServiceResult::pending
    );
    service.pump(service.user);
    expect_record(
        at,
        "{[GameManager<I:accept=1><S:command=matchmaking_answer><S:offer_id=" + longest_offer +
            ">]}"
    );
    OA_CHECK(service.matchmaking_take(service.user, &notice));
    OA_CHECK(notice.kind == MatchmakingNoticeKind::go && notice.go.game_known);
    OA_CHECK(screens::matchmaking_apply_go(&choices, &notice.go).launch_join);
    OA_CHECK(choices.game_id == longest_game && choices.offer_id == longest_offer);
}

/// Rejects an oversized id before it can become a different offer or game.
void check_too_long(BoneyardsService& service) {
    QuickPlayQuery quick{};
    MatchmakingQuery match{};
    OA_CHECK(service.quickplay_join(service.user, &quick) == ServiceResult::pending);
    OA_CHECK(service.matchmaking_join(service.user, &match) == ServiceResult::pending);
    service.pump(service.user);
    QuickPlayNotice offer{};
    MatchmakingNotice opponent{};
    OA_CHECK(!service.quickplay_take(service.user, &offer));
    OA_CHECK(!service.matchmaking_take(service.user, &opponent));
    const auto before = rover_replay_sent_count();
    const std::string id = longest_offer + "0";
    OA_CHECK(service.quickplay_answer(service.user, id.c_str(), 1) == ServiceResult::failed);
    OA_CHECK(service.matchmaking_answer(service.user, id.c_str(), 0) == ServiceResult::failed);
    service.pump(service.user);
    OA_CHECK(rover_replay_sent_count() == before);
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(argc == 2);
    for (const auto& profile : {oa::rover::totala_profile(), oa::rover::kingdoms_profile()}) {
        char error[512]{};
        const bool installed = argc == 2 && rover_replay_install(argv[1], error, sizeof error);
        OA_CHECK(installed);
        if (!installed) {
            std::fprintf(stderr, "%s\n", error);
            break;
        }
        auto service = rover_session_service(profile);
        const auto activation = service.activate(service.user);
        OA_CHECK(activation == ActivationResult::ok);
        if (activation == ActivationResult::ok) {
            check_offer(service, "c0ffee0a11b223", "a1b2c3d4e5f607");
            check_offer(service, "0c0ffee0d15ea50", "a1b2c3d4e5f6078");
            check_offer(service, "0c0ffee0d15ea501", "a1b2c3d4e5f60789");
            check_offer(service, longest_game, longest_offer);
            check_matchmaking(service);
            check_too_long(service);
            service.close(service.user);
        }
        rover_replay_uninstall();
    }
    return oa::test::check_exit_status();
}
