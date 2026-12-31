// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each way a vote ends: enough votes, an ally's no, too many against and time.
#include "oa/netgame/vote_reject.hpp"
#include "oa/test/check.hpp"

using namespace oa::netgame;
using namespace oa::netgame::match;

int main() {
    constexpr uint32_t target = 7, window = 60 * vote_time_ticks_per_second;
    VoteBoard board{};
    auto* vote = vote_open(board, target, vote_flag_manual, 0, window);
    OA_CHECK(vote != nullptr && vote_find(board, target) == vote);
    OA_CHECK(vote_open(board, target, vote_flag_timeout, 0, window) == nullptr);
    OA_CHECK(vote_seconds_left(*vote, vote_time_ticks_per_second) == 59);

    // Four players need three yes votes, one of them from the target's ally in slot 2.
    const VoteElectorate four{4, 1u << 2};
    vote_cast(*vote, 0, true);
    vote_cast(*vote, 1, true);
    OA_CHECK(vote_tally(*vote, four, 0) == VoteResult::open);
    vote_cast(*vote, 3, true);
    OA_CHECK(vote_tally(*vote, four, 0) == VoteResult::open);
    vote_cast(*vote, 2, true);
    OA_CHECK(vote_tally(*vote, four, 0) == VoteResult::passed);
    vote_cast(*vote, 2, false);
    vote_cast(*vote, 3, false);
    OA_CHECK(vote_tally(*vote, four, 0) == VoteResult::failed);

    // A manual vote that fails keeps the player from another for a while.
    vote_close(board, *vote, VoteResult::failed, 0);
    constexpr uint32_t rested = vote_cooldown_seconds * vote_time_ticks_per_second;
    OA_CHECK(vote_open(board, target, vote_flag_manual, rested - 1, window) == nullptr);
    vote = vote_open(board, target, vote_flag_timeout, rested, window);
    OA_CHECK(vote != nullptr);

    // Time decides for removing a player who stopped answering.
    OA_CHECK(vote_needed(*vote, 1) == 1 && vote_needed(*vote, 4) == timeout_vote_quorum);
    OA_CHECK(vote_tally(*vote, {2, 0}, rested + window - 1) == VoteResult::open);
    OA_CHECK(vote_tally(*vote, {2, 0}, rested + window) == VoteResult::passed);
    return oa::test::check_exit_status();
}
