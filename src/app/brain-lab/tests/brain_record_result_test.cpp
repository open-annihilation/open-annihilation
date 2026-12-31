// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A --brain-record result line for a seat that won, one that lost, and one
// that drew when time ran out with more than one team still in play.

#include "oa/app/brain_lab.hpp"

#include "oa/test/check.hpp"

namespace {

void result_lines_name_a_win_a_loss_and_a_draw() {
    const oa::app::BrainRecordSeat won{1, 0, true, 12, "won", "last-standing"};
    const oa::app::BrainRecordSeat lost{2, 1, false, 0, "lost", "last-standing"};
    const oa::app::BrainRecordSeat drew{3, 0, false, 4, "draw", "time"};
    OA_CHECK(
        oa::app::brain_record_result_line(won, 900) ==
        "{\"kind\":\"result\",\"seat\":1,\"winner\":true,\"tick\":900,\"units\":12,"
        "\"team\":0,\"outcome\":\"won\",\"reason\":\"last-standing\"}\n"
    );
    OA_CHECK(
        oa::app::brain_record_result_line(lost, 900) ==
        "{\"kind\":\"result\",\"seat\":2,\"winner\":false,\"tick\":900,\"units\":0,"
        "\"team\":1,\"outcome\":\"lost\",\"reason\":\"last-standing\"}\n"
    );
    OA_CHECK(
        oa::app::brain_record_result_line(drew, 1800) ==
        "{\"kind\":\"result\",\"seat\":3,\"winner\":false,\"tick\":1800,\"units\":4,"
        "\"team\":0,\"outcome\":\"draw\",\"reason\":\"time\"}\n"
    );
    OA_CHECK(oa::app::brain_record_outcome(true, 12, "last-standing") == "won");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "last-standing") == "lost");
    OA_CHECK(oa::app::brain_record_outcome(false, 4, "time") == "draw");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "time") == "lost");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "draw") == "draw");
    OA_CHECK(oa::app::brain_record_outcome(false, 3, "first-defeat") == "draw");
    OA_CHECK(oa::app::brain_record_outcome(false, 0, "first-defeat") == "lost");
}

void a_builtin_seat_at_hard_keeps_its_own_level() {
    OA_CHECK(oa::app::brain_record_builtin_level("hard") == "hard");
    OA_CHECK(oa::app::brain_record_builtin_level("easy") == "easy");
    OA_CHECK(oa::app::brain_record_builtin_level("medium") == "medium");
    OA_CHECK(oa::app::brain_record_builtin_level("") == "hard");
}

void a_turn_line_names_the_tick_the_seat_and_the_cost() {
    OA_CHECK(
        oa::app::brain_record_turn_line(30, 2, 15, 1000) ==
        "{\"kind\":\"turn\",\"tick\":30,\"seat\":2,\"micros\":15,\"charge\":1000}\n"
    );
}

void a_replay_result_names_the_deciding_alliance() {
    const uint8_t pair[] = {1, 2};
    OA_CHECK(
        oa::app::brain_record_replay_result_line(1, "won", 53979, 0, 53976, std::nullopt, pair) ==
        "{\"kind\":\"result\",\"seat\":1,\"winner\":true,\"tick\":53979,\"units\":0,"
        "\"outcome\":\"won\",\"reason\":\"replay\",\"decided\":53976,\"alliance\":[1,2]}\n"
    );
    OA_CHECK(
        oa::app::brain_record_replay_result_line(4, "lost", 53979, 0, 53976, std::nullopt, pair) ==
        "{\"kind\":\"result\",\"seat\":4,\"winner\":false,\"tick\":53979,\"units\":0,"
        "\"outcome\":\"lost\",\"reason\":\"replay\",\"decided\":53976,\"alliance\":[1,2]}\n"
    );
    const uint8_t other[] = {1, 3};
    OA_CHECK(
        oa::app::brain_record_replay_result_line(2, "won", 43465, 0, 43234, 600, other) ==
        "{\"kind\":\"result\",\"seat\":2,\"winner\":true,\"tick\":43465,\"units\":0,"
        "\"outcome\":\"won\",\"reason\":\"removed\",\"decided\":43234,\"removed\":600,"
        "\"alliance\":[1,3]}\n"
    );
    OA_CHECK(
        oa::app::brain_record_replay_result_line(2, "unknown", 3000, 11, std::nullopt, 600, {}) ==
        "{\"kind\":\"result\",\"seat\":2,\"winner\":false,\"tick\":3000,\"units\":11,"
        "\"outcome\":\"unknown\",\"reason\":\"removed\",\"removed\":600}\n"
    );
    OA_CHECK(
        oa::app::brain_record_replay_result_line(
            2, "lost", 3000, 0, std::nullopt, std::nullopt, pair
        ) == "{\"kind\":\"result\",\"seat\":2,\"winner\":false,\"tick\":3000,\"units\":0,"
             "\"outcome\":\"lost\",\"reason\":\"replay\"}\n"
    );
}

void a_lab_window_keeps_no_log_file() {
    const oa::app::BrainLogHold lab = oa::app::brain_log_hold(true, false, false, false);
    OA_CHECK(!lab.files && lab.lines && !lab.samples && !lab.orders && lab.log_hooks);
    const oa::app::BrainLogHold none = oa::app::brain_log_hold(false, false, false, false);
    OA_CHECK(!none.files && !none.lines && !none.samples && !none.orders && !none.log_hooks);
    const oa::app::BrainLogHold traced = oa::app::brain_log_hold(false, true, false, false);
    OA_CHECK(traced.files && traced.lines && !traced.samples && traced.log_hooks);
    const oa::app::BrainLogHold recorded = oa::app::brain_log_hold(false, false, true, false);
    OA_CHECK(recorded.files && !recorded.lines && recorded.samples && recorded.log_hooks);
    const oa::app::BrainLogHold orders = oa::app::brain_log_hold(false, false, false, true);
    OA_CHECK(
        orders.files && !orders.lines && !orders.samples && orders.orders && !orders.log_hooks
    );
    const oa::app::BrainLogHold both = oa::app::brain_log_hold(true, false, false, true);
    OA_CHECK(both.files && both.lines && both.orders && both.log_hooks);
}

} // namespace

// brain_lab_test.cpp owns main and calls this.
void brain_record_result_lines_are_checked();

void brain_record_result_lines_are_checked() {
    result_lines_name_a_win_a_loss_and_a_draw();
    a_builtin_seat_at_hard_keeps_its_own_level();
    a_turn_line_names_the_tick_the_seat_and_the_cost();
    a_replay_result_names_the_deciding_alliance();
    a_lab_window_keeps_no_log_file();
}
